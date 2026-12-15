// QA-10a: opening a media file for NativeVideoPlayer (containers, decoders, hardware decode, first frame)
// and releasing it again. Playback and the worker pipeline live in the other native_video_player*.cpp files.

#include "native_video_player.hpp"
#include "native_video_player_internal.hpp"
#include "tr_text.hpp"
#include "../core/logger.hpp"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixfmt.h>
}

#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>

namespace playtape::frontend {

namespace {

#ifdef _WIN32
AVPixelFormat hw_get_format(AVCodecContext *ctx, const AVPixelFormat *pix_fmts)
{
	const int wanted = ctx && ctx->opaque ? *static_cast<const int *>(ctx->opaque) : AV_PIX_FMT_D3D11;
	for (const AVPixelFormat *format = pix_fmts; format && *format != AV_PIX_FMT_NONE; ++format) {
		if (*format == wanted) {
			return *format;
		}
	}
	return AV_PIX_FMT_NONE;
}

bool codec_supports_d3d11(const AVCodec *codec, int &pix_fmt)
{
	if (!codec) return false;
	for (int i = 0;; ++i) {
		const AVCodecHWConfig *config = avcodec_get_hw_config(codec, i);
		if (!config) break;
		if (config->device_type == AV_HWDEVICE_TYPE_D3D11VA &&
		    (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX)) {
			pix_fmt = config->pix_fmt;
			return true;
		}
	}
	return false;
}

// Hardware decode pays off for 4K AV1 (the recording codec where software
// decoding is slow) but is slower for short H.264 clips. Keep other codecs on
// the software path until the benchmark says otherwise.
bool prefer_d3d11_decoder(AVCodecID id, int width, int height)
{
	return id == AV_CODEC_ID_AV1 && width > 0 && height > 0 &&
	       static_cast<int64_t>(width) * height >= 2560LL * 1440;
}

const AVCodec *find_d3d11_decoder(AVCodecID id, int &pix_fmt)
{
	void *iterator = nullptr;
	for (const AVCodec *codec = av_codec_iterate(&iterator); codec;
	     codec = av_codec_iterate(&iterator)) {
		if (codec->id != id || !av_codec_is_decoder(codec)) continue;
		if (codec_supports_d3d11(codec, pix_fmt)) {
			return codec;
		}
	}
	return nullptr;
}

// PERF-02: the env vars are debugging/CI escape hatches (force is useful for comparing other codecs).
bool wants_hw_decode(const AVCodecParameters *params)
{
	if (qEnvironmentVariableIsSet("PLAYTAPE_DISABLE_HWDECODE")) return false;
	return qEnvironmentVariableIsSet("PLAYTAPE_FORCE_HWDECODE") ||
	       prefer_d3d11_decoder(params->codec_id, params->width, params->height);
}
#endif

// Frame rate of the stream: r_frame_rate, then avg_frame_rate, else 60.
double stream_fps(const AVStream *stream)
{
	if (stream->r_frame_rate.den > 0 && stream->r_frame_rate.num > 0) return av_q2d(stream->r_frame_rate);
	if (stream->avg_frame_rate.den > 0 && stream->avg_frame_rate.num > 0) return av_q2d(stream->avg_frame_rate);
	return 60.0;
}

int count_audio_streams(const AVFormatContext *ctx)
{
	int count = 0;
	for (unsigned i = 0; i < ctx->nb_streams; ++i) {
		if (ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) ++count;
	}
	return count;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// Releasing

void NativeVideoPlayer::clear_pcm_locked()
{
	m_pcm.clear();
	m_pcm_offset = 0;
	m_pcm_start_ms = 0;
}

void NativeVideoPlayer::clear_pcm()
{
	std::lock_guard<std::mutex> lock(m_pipeline_mutex);
	clear_pcm_locked();
}

// Per-file state of the decoder, back to "nothing open". The FFmpeg free functions accept null pointers
// and null them, so there is no need to test each one first.
void NativeVideoPlayer::reset_stream_state()
{
	av_frame_free(&m_raw_frame);
	av_frame_free(&m_audio_frame);
	av_frame_free(&m_hw_frame);
	av_frame_free(&m_due_frame);
	av_packet_free(&m_packet);
	if (m_sws_ctx) sws_freeContext(m_sws_ctx);
	m_sws_ctx = nullptr;
	m_sws_target_size = QSize();
	swr_free(&m_swr_ctx);
	avcodec_free_context(&m_v_codec_ctx);
	av_buffer_unref(&m_hw_device_ctx);
	avcodec_free_context(&m_a_codec_ctx);
	avformat_close_input(&m_fmt_ctx);

	m_demux_finished = false;
	m_video_draining = false;
	m_video_finished = false;
	m_media_start_ms = 0;
	m_last_video_ms = 0;
	m_hw_decoding = false;
	m_hw_pix_fmt = -1;
	m_video_stream_idx = -1;
	m_audio_stream_idx = -1;
	m_audio_track_count = 0;
	m_width = 0;
	m_height = 0;
	m_fps = 60.0;
	m_codec_name.clear();
	m_current_image = QImage();
}

void NativeVideoPlayer::free_ffmpeg_resources()
{
	QMutexLocker locker(&m_render_mutex);
	reset_stream_state();

	std::lock_guard<std::mutex> lock(m_pipeline_mutex);
	m_frame_queue.clear();
	clear_pcm_locked();
	m_input_eof = false;
	m_seek_requested = false;
}

void NativeVideoPlayer::unload()
{
	stop_pipeline();
	pause();
	cleanup_audio_sink();
	free_ffmpeg_resources();
	m_file_path.clear();
	m_current_pos_ms = 0;
	m_duration_ms = 0;
	update();
}

// ---------------------------------------------------------------------------------------------
// Audio sink

void NativeVideoPlayer::init_audio_sink()
{
	cleanup_audio_sink();
	if (m_audio_stream_idx < 0 || !m_a_codec_ctx) return;

	if (m_external_audio) {
		m_audio_io = m_external_audio;
	} else if (!s_test_mode) {
		create_default_audio_sink();
	}

	// SwrContext converts whatever the file has to 48 kHz stereo 16-bit PCM.
	AVChannelLayout out_ch_layout;
	av_channel_layout_default(&out_ch_layout, 2);
	const int ret = swr_alloc_set_opts2(&m_swr_ctx, &out_ch_layout, AV_SAMPLE_FMT_S16, video::audio_sample_rate,
					    &m_a_codec_ctx->ch_layout, m_a_codec_ctx->sample_fmt,
					    m_a_codec_ctx->sample_rate, 0, nullptr);
	const bool ready = ret >= 0 && m_swr_ctx && swr_init(m_swr_ctx) >= 0;
	if (!ready) swr_free(&m_swr_ctx);
}

void NativeVideoPlayer::create_default_audio_sink()
{
	QAudioFormat format;
	format.setSampleRate(video::audio_sample_rate);
	format.setChannelCount(2);
	format.setSampleFormat(QAudioFormat::Int16);
	m_audio_sink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format, this);
	m_audio_sink->setVolume(m_muted ? 0.0f : m_volume);
}

void NativeVideoPlayer::cleanup_audio_sink()
{
	if (m_audio_sink) {
		m_audio_sink->stop();
		delete m_audio_sink;
		m_audio_sink = nullptr;
	}
	m_audio_io = nullptr;
	clear_pcm();
}

// ---------------------------------------------------------------------------------------------
// Opening

bool NativeVideoPlayer::open_input(const QString &file_path)
{
	const std::string path_std = file_path.toStdString();
	int ret = avformat_open_input(&m_fmt_ctx, path_std.c_str(), nullptr, nullptr);
	if (ret < 0) {
		char err[256];
		av_strerror(ret, err, sizeof(err));
		emit error_occurred(QString(tr_text("PlayTape.VideoPlayer.OpenError", "Błąd otwarcia pliku: %1")).arg(err));
		return false;
	}
	ret = avformat_find_stream_info(m_fmt_ctx, nullptr);
	if (ret < 0) {
		emit error_occurred(tr_text("PlayTape.VideoPlayer.NoStreams", "Nie udało się odczytać strumieni wideo."));
		free_ffmpeg_resources();
		return false;
	}
	return true;
}

// Duration, start offset and the audio track count (so the editor can show its badge without a
// second blocking ffprobe call).
void NativeVideoPlayer::read_container_info()
{
	m_duration_ms = m_fmt_ctx->duration > 0 ? (m_fmt_ctx->duration * 1000) / AV_TIME_BASE : 0;
	m_media_start_ms = m_fmt_ctx->start_time == AV_NOPTS_VALUE
		? 0
		: av_rescale_q(m_fmt_ctx->start_time, AV_TIME_BASE_Q, AVRational{1, 1000});
	m_audio_track_count = count_audio_streams(m_fmt_ctx);
}

// Allocates the video decoder context for `codec` from the stream parameters.
bool NativeVideoPlayer::alloc_video_context(const AVCodec *codec, const AVStream *stream)
{
	avcodec_free_context(&m_v_codec_ctx);
	m_v_codec_ctx = avcodec_alloc_context3(codec);
	if (!m_v_codec_ctx || avcodec_parameters_to_context(m_v_codec_ctx, stream->codecpar) < 0) return false;
	m_v_codec_ctx->thread_count = 4;
	m_v_codec_ctx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
	return true;
}

#ifdef _WIN32
bool NativeVideoPlayer::start_hw_decoder(const AVStream *stream, const AVCodec *hw_codec, int hw_pix_fmt)
{
	if (av_hwdevice_ctx_create(&m_hw_device_ctx, AV_HWDEVICE_TYPE_D3D11VA, nullptr, nullptr, 0) < 0) return false;
	if (!alloc_video_context(hw_codec, stream)) return false;
	m_hw_pix_fmt = hw_pix_fmt;
	m_v_codec_ctx->hw_device_ctx = av_buffer_ref(m_hw_device_ctx);
	m_v_codec_ctx->get_format = hw_get_format;
	m_v_codec_ctx->opaque = &m_hw_pix_fmt;
	if (avcodec_open2(m_v_codec_ctx, hw_codec, nullptr) < 0) return false;
	m_hw_decoding = true;
	return true;
}

void NativeVideoPlayer::discard_failed_hw_decoder()
{
	avcodec_free_context(&m_v_codec_ctx);
	av_buffer_unref(&m_hw_device_ctx);
	m_hw_pix_fmt = -1;
}
#endif

// PERF-02: prefer a D3D11VA-capable decoder for 4K AV1; on any failure the caller falls back to the
// software decoder. True when hardware decoding is active (and `codec` is the hardware decoder).
bool NativeVideoPlayer::try_open_hw_video(const AVStream *stream, const AVCodec *&codec)
{
#ifdef _WIN32
	if (!wants_hw_decode(stream->codecpar)) return false;
	int hw_pix_fmt = -1;
	const AVCodec *hw_codec = find_d3d11_decoder(stream->codecpar->codec_id, hw_pix_fmt);
	if (!hw_codec) return false;
	if (start_hw_decoder(stream, hw_codec, hw_pix_fmt)) {
		codec = hw_codec;
		return true;
	}
	discard_failed_hw_decoder();
	return false;
#else
	Q_UNUSED(stream);
	Q_UNUSED(codec);
	return false;
#endif
}

bool NativeVideoPlayer::open_software_video(const AVStream *stream, const AVCodec *codec)
{
	if (alloc_video_context(codec, stream) && avcodec_open2(m_v_codec_ctx, codec, nullptr) >= 0) return true;
	avcodec_free_context(&m_v_codec_ctx);
	return false;
}

void NativeVideoPlayer::read_video_properties(const AVStream *stream, const AVCodec *codec)
{
	m_width = m_v_codec_ctx->width;
	m_height = m_v_codec_ctx->height;
	m_codec_name = QString::fromUtf8(codec->name).toUpper();
	m_fps = stream_fps(stream);
}

// Locates the video stream and opens a decoder (hardware first, then software); leaves
// m_video_stream_idx at -1 when no stream could be opened.
void NativeVideoPlayer::open_video_stream()
{
	const AVCodec *codec = nullptr;
	m_video_stream_idx = av_find_best_stream(m_fmt_ctx, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
	if (m_video_stream_idx < 0 || !codec) return;

	const AVStream *stream = m_fmt_ctx->streams[m_video_stream_idx];
	if (!try_open_hw_video(stream, codec) && !open_software_video(stream, codec)) {
		m_video_stream_idx = -1;
		return;
	}
	read_video_properties(stream, codec);
}

void NativeVideoPlayer::open_audio_stream()
{
	const AVCodec *codec = nullptr;
	m_audio_stream_idx = av_find_best_stream(m_fmt_ctx, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
	if (m_audio_stream_idx < 0 || !codec) return;

	const AVStream *stream = m_fmt_ctx->streams[m_audio_stream_idx];
	m_a_codec_ctx = avcodec_alloc_context3(codec);
	if (m_a_codec_ctx) avcodec_parameters_to_context(m_a_codec_ctx, stream->codecpar);
	if (m_a_codec_ctx && avcodec_open2(m_a_codec_ctx, codec, nullptr) >= 0) {
		init_audio_sink();
		return;
	}
	avcodec_free_context(&m_a_codec_ctx);
	m_audio_stream_idx = -1;
}

// The RGB buffer is created lazily in scale_frame_to_image() at the current preview size.
bool NativeVideoPlayer::allocate_frames()
{
	m_raw_frame = av_frame_alloc();
	m_audio_frame = av_frame_alloc();
	m_hw_frame = av_frame_alloc();
	m_due_frame = av_frame_alloc();
	m_packet = av_packet_alloc();
	return m_raw_frame && m_audio_frame && m_hw_frame && m_due_frame && m_packet;
}

// Decodes the first frame on the loading thread so the preview is never black. Later decoding and
// seeking use the pipeline worker.
void NativeVideoPlayer::show_first_frame()
{
	m_decode_size = render_target_size(true);
	m_audio_start_ms = 0;
	reset_audio();
	QImage first_frame;
	qint64 first_pos = 0;
	decode_frame_at(0, 0, first_frame, first_pos);
	m_current_pos_ms = first_pos;
	m_last_video_ms = first_pos;
	if (!first_frame.isNull()) m_current_image = std::move(first_frame);

	start_pipeline();
	emit position_changed(first_pos);
	emit frame_rendered(first_pos);
	update();
}

bool NativeVideoPlayer::load(const QString &file_path)
{
	unload();
	m_file_path = file_path;
	if (!open_input(file_path)) return false;

	read_container_info();
	open_video_stream();
	open_audio_stream();
	if (m_video_stream_idx < 0) {
		emit error_occurred("Brak kompatybilnego strumienia wideo w pliku.");
		cleanup_audio_sink();
		free_ffmpeg_resources();
		return false;
	}
	if (!allocate_frames()) {
		unload();
		return false;
	}

	emit duration_changed(m_duration_ms);
	show_first_frame();
	return true;
}

} // namespace playtape::frontend
