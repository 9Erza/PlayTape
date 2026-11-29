#include "native_video_player.hpp"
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

#include <QPainter>
#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <algorithm>

namespace playtape::frontend {

namespace {
constexpr int audio_sample_rate = 48000;
constexpr int audio_frame_bytes = 2 * sizeof(int16_t);
constexpr qsizetype audio_queue_limit = audio_sample_rate * audio_frame_bytes;
constexpr int playback_packet_budget = 96;
constexpr size_t max_queued_frames = 3;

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
#endif
} // namespace

NativeVideoPlayer::NativeVideoPlayer(QWidget *parent)
	: QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent, true);
	setStyleSheet("background-color: #000000;");
	setMinimumHeight(240);

	connect(&m_playback_timer, &QTimer::timeout, this, &NativeVideoPlayer::on_playback_timer_tick);
}

NativeVideoPlayer::NativeVideoPlayer(QIODevice &audio_output, QWidget *parent)
	: NativeVideoPlayer(parent)
{
	m_external_audio = &audio_output;
}

NativeVideoPlayer::~NativeVideoPlayer()
{
	unload();
}

void NativeVideoPlayer::free_ffmpeg_resources()
{
	QMutexLocker locker(&m_render_mutex);

	if (m_raw_frame) {
		av_frame_free(&m_raw_frame);
		m_raw_frame = nullptr;
	}
	if (m_audio_frame) {
		av_frame_free(&m_audio_frame);
		m_audio_frame = nullptr;
	}
	if (m_hw_frame) {
		av_frame_free(&m_hw_frame);
		m_hw_frame = nullptr;
	}
	if (m_due_frame) {
		av_frame_free(&m_due_frame);
		m_due_frame = nullptr;
	}
	m_demux_finished = false;
	m_video_draining = false;
	m_video_finished = false;
	m_media_start_ms = 0;
	m_last_video_ms = 0;
	if (m_packet) {
		av_packet_free(&m_packet);
		m_packet = nullptr;
	}
	m_sws_target_size = QSize();
	if (m_sws_ctx) {
		sws_freeContext(m_sws_ctx);
		m_sws_ctx = nullptr;
	}
	if (m_swr_ctx) {
		swr_free(&m_swr_ctx);
		m_swr_ctx = nullptr;
	}
	if (m_v_codec_ctx) {
		avcodec_free_context(&m_v_codec_ctx);
		m_v_codec_ctx = nullptr;
	}
	if (m_hw_device_ctx) {
		av_buffer_unref(&m_hw_device_ctx);
		m_hw_device_ctx = nullptr;
	}
	m_hw_decoding = false;
	m_hw_pix_fmt = -1;
	if (m_a_codec_ctx) {
		avcodec_free_context(&m_a_codec_ctx);
		m_a_codec_ctx = nullptr;
	}
	if (m_fmt_ctx) {
		avformat_close_input(&m_fmt_ctx);
		m_fmt_ctx = nullptr;
	}

	m_video_stream_idx = -1;
	m_audio_stream_idx = -1;
	m_audio_track_count = 0;
	m_width = 0;
	m_height = 0;
	m_fps = 60.0;
	m_codec_name.clear();
	m_current_image = QImage();

	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_frame_queue.clear();
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
		m_input_eof = false;
		m_seek_requested = false;
	}
}

void NativeVideoPlayer::init_audio_sink()
{
	cleanup_audio_sink();

	if (m_audio_stream_idx < 0 || !m_a_codec_ctx) {
		return;
	}

	if (!m_external_audio) {
		QAudioFormat format;
		format.setSampleRate(audio_sample_rate);
		format.setChannelCount(2);
		format.setSampleFormat(QAudioFormat::Int16);
		m_audio_sink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format, this);
		m_audio_sink->setVolume(m_muted ? 0.0f : m_volume);
	} else {
		m_audio_io = m_external_audio;
	}

	// Setup SwrContext for audio conversion to 48kHz Stereo 16-bit PCM
	AVChannelLayout out_ch_layout;
	av_channel_layout_default(&out_ch_layout, 2);

	int ret = swr_alloc_set_opts2(&m_swr_ctx,
	                              &out_ch_layout,
	                              AV_SAMPLE_FMT_S16,
	                              audio_sample_rate,
	                              &m_a_codec_ctx->ch_layout,
	                              m_a_codec_ctx->sample_fmt,
	                              m_a_codec_ctx->sample_rate,
	                              0, nullptr);
	if (ret < 0 || !m_swr_ctx || swr_init(m_swr_ctx) < 0) {
		swr_free(&m_swr_ctx);
	}
}

void NativeVideoPlayer::cleanup_audio_sink()
{
	if (m_audio_sink) {
		m_audio_sink->stop();
		delete m_audio_sink;
		m_audio_sink = nullptr;
	}
	m_audio_io = nullptr;
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
	}
}

qint64 NativeVideoPlayer::playback_clock_ms() const
{
	return m_playing ? m_play_start_ms + m_play_clock.elapsed() : m_current_pos_ms;
}

bool NativeVideoPlayer::audio_output_alive()
{
	if (!m_audio_sink && m_audio_io && m_external_audio.isNull()) {
		// The caller-owned sink disappeared while the player was open.
		m_audio_io = nullptr;
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
	}
	return m_audio_io != nullptr || m_audio_sink != nullptr;
}

void NativeVideoPlayer::reset_audio()
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
	}
	if (m_audio_sink) {
		m_audio_sink->reset();
		m_audio_io = m_playing ? m_audio_sink->start() : nullptr;
	} else if (m_external_audio) {
		m_external_audio->reset();
	}
}

bool NativeVideoPlayer::load(const QString &file_path)
{
	unload();

	m_file_path = file_path;
	std::string path_std = file_path.toStdString();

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

	if (m_fmt_ctx->duration > 0) {
		m_duration_ms = (m_fmt_ctx->duration * 1000) / AV_TIME_BASE;
	} else {
		m_duration_ms = 0;
	}

	m_media_start_ms = m_fmt_ctx->start_time == AV_NOPTS_VALUE ? 0
		: av_rescale_q(m_fmt_ctx->start_time, AV_TIME_BASE_Q, AVRational{1, 1000});

	// Count audio tracks once so the editor can show its badge without a
	// second blocking ffprobe call.
	m_audio_track_count = 0;
	for (unsigned i = 0; i < m_fmt_ctx->nb_streams; ++i) {
		if (m_fmt_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
			++m_audio_track_count;
		}
	}

	// 1. Locate video stream
	const AVCodec *v_codec = nullptr;
	m_video_stream_idx = av_find_best_stream(m_fmt_ctx, AVMEDIA_TYPE_VIDEO, -1, -1, &v_codec, 0);
	if (m_video_stream_idx >= 0 && v_codec) {
		AVStream *st = m_fmt_ctx->streams[m_video_stream_idx];

		const auto open_video = [&](const AVCodec *codec) {
			if (m_v_codec_ctx) {
				avcodec_free_context(&m_v_codec_ctx);
			}
			m_v_codec_ctx = avcodec_alloc_context3(codec);
			if (!m_v_codec_ctx ||
			    avcodec_parameters_to_context(m_v_codec_ctx, st->codecpar) < 0) {
				return false;
			}
			m_v_codec_ctx->thread_count = 4;
			m_v_codec_ctx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
			return true;
		};

#ifdef _WIN32
		// PERF-02: prefer a D3D11VA-capable decoder for 4K AV1, then fall back to
		// the regular software decoder. The env vars are debugging/CI escape
		// hatches (force is useful for comparing other codecs).
		const bool force_hw = qEnvironmentVariableIsSet("PLAYTAPE_FORCE_HWDECODE");
		if (!qEnvironmentVariableIsSet("PLAYTAPE_DISABLE_HWDECODE") &&
		    (force_hw || prefer_d3d11_decoder(st->codecpar->codec_id, st->codecpar->width,
						     st->codecpar->height))) {
			int hw_pix_fmt = -1;
			if (const AVCodec *hw_codec = find_d3d11_decoder(st->codecpar->codec_id, hw_pix_fmt)) {
				const bool device_ready =
					av_hwdevice_ctx_create(&m_hw_device_ctx, AV_HWDEVICE_TYPE_D3D11VA,
							       nullptr, nullptr, 0) >= 0;
				if (device_ready && open_video(hw_codec)) {
					m_hw_pix_fmt = hw_pix_fmt;
					m_v_codec_ctx->hw_device_ctx = av_buffer_ref(m_hw_device_ctx);
					m_v_codec_ctx->get_format = hw_get_format;
					m_v_codec_ctx->opaque = &m_hw_pix_fmt;
					if (avcodec_open2(m_v_codec_ctx, hw_codec, nullptr) >= 0) {
						m_hw_decoding = true;
						v_codec = hw_codec;
					}
				}
				if (!m_hw_decoding) {
					if (m_v_codec_ctx) {
						avcodec_free_context(&m_v_codec_ctx);
					}
					if (m_hw_device_ctx) {
						av_buffer_unref(&m_hw_device_ctx);
					}
					m_hw_pix_fmt = -1;
				}
			}
		}
#endif
		if (!m_hw_decoding) {
			if (!open_video(v_codec) || avcodec_open2(m_v_codec_ctx, v_codec, nullptr) < 0) {
				if (m_v_codec_ctx) {
					avcodec_free_context(&m_v_codec_ctx);
				}
				m_video_stream_idx = -1;
			}
		}

		if (m_video_stream_idx >= 0) {
			m_width = m_v_codec_ctx->width;
			m_height = m_v_codec_ctx->height;
			m_codec_name = QString::fromUtf8(v_codec->name).toUpper();

			if (st->r_frame_rate.den > 0 && st->r_frame_rate.num > 0) {
				m_fps = av_q2d(st->r_frame_rate);
			} else if (st->avg_frame_rate.den > 0 && st->avg_frame_rate.num > 0) {
				m_fps = av_q2d(st->avg_frame_rate);
			} else {
				m_fps = 60.0;
			}
		}
	}

	// 2. Locate audio stream
	const AVCodec *a_codec = nullptr;
	m_audio_stream_idx = av_find_best_stream(m_fmt_ctx, AVMEDIA_TYPE_AUDIO, -1, -1, &a_codec, 0);
	if (m_audio_stream_idx >= 0 && a_codec) {
		AVStream *ast = m_fmt_ctx->streams[m_audio_stream_idx];
		m_a_codec_ctx = avcodec_alloc_context3(a_codec);
		avcodec_parameters_to_context(m_a_codec_ctx, ast->codecpar);
		if (avcodec_open2(m_a_codec_ctx, a_codec, nullptr) >= 0) {
			init_audio_sink();
		} else {
			avcodec_free_context(&m_a_codec_ctx);
			m_audio_stream_idx = -1;
		}
	}

	if (m_video_stream_idx < 0) {
		emit error_occurred("Brak kompatybilnego strumienia wideo w pliku.");
		cleanup_audio_sink();
		free_ffmpeg_resources();
		return false;
	}

	// Allocate frames & packets. The RGB buffer is created lazily in
	// scale_frame_to_image() at the current preview size.
	m_raw_frame = av_frame_alloc();
	m_audio_frame = av_frame_alloc();
	m_hw_frame = av_frame_alloc();
	m_due_frame = av_frame_alloc();
	m_packet = av_packet_alloc();
	if (!m_raw_frame || !m_audio_frame || !m_hw_frame || !m_due_frame || !m_packet) {
		unload();
		return false;
	}

	emit duration_changed(m_duration_ms);

	// Decode the first frame on the loading thread so the preview is never
	// black. Later decoding and seeking use the pipeline worker.
	m_decode_size = render_target_size(true);
	m_audio_start_ms = 0;
	reset_audio();
	QImage first_frame;
	qint64 first_pos = 0;
	decode_frame_at(0, 0, first_frame, first_pos);
	m_current_pos_ms = first_pos;
	m_last_video_ms = first_pos;
	if (!first_frame.isNull()) {
		m_current_image = std::move(first_frame);
	}

	start_pipeline();
	emit position_changed(first_pos);
	emit frame_rendered(first_pos);
	update();

	return true;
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

QSize NativeVideoPlayer::render_target_size(bool fit_to_widget) const
{
	const QSize video(m_width, m_height);
	if (!fit_to_widget || !video.isValid() || video.isEmpty()) {
		return video;
	}

	const QSize box = size();
	if (!box.isValid() || box.isEmpty()) {
		return video;
	}

	QSize target = video.scaled(box, Qt::KeepAspectRatio);
	if (target.isEmpty()) {
		return video;
	}
	// Never upscale in sws: the painter handles the rare small-video case.
	return target.boundedTo(video);
}

bool NativeVideoPlayer::scale_frame_to_image(AVFrame *frame, QImage &image, const QSize &target)
{
	if (!frame || !m_v_codec_ctx || m_width <= 0 || m_height <= 0 || target.isEmpty()) {
		return false;
	}

	if (!m_sws_ctx || m_sws_target_size != target) {
		if (m_sws_ctx) {
			sws_freeContext(m_sws_ctx);
			m_sws_ctx = nullptr;
		}
		m_sws_ctx = sws_getContext(m_width, m_height, static_cast<AVPixelFormat>(frame->format), target.width(),
					   target.height(), AV_PIX_FMT_RGB32, SWS_BILINEAR, nullptr, nullptr,
					   nullptr);
		m_sws_target_size = m_sws_ctx ? target : QSize();
		if (!m_sws_ctx) {
			return false;
		}
	}

	QImage scaled(target, QImage::Format_RGB32);
	if (scaled.isNull()) return false;
	uint8_t *dst_data[4] = {scaled.bits(), nullptr, nullptr, nullptr};
	int dst_linesize[4] = {static_cast<int>(scaled.bytesPerLine()), 0, 0, 0};
	if (sws_scale(m_sws_ctx, frame->data, frame->linesize, 0, m_height, dst_data, dst_linesize) <= 0) {
		return false;
	}
	image = std::move(scaled);
	return true;
}

void NativeVideoPlayer::play()
{
	if (m_playing || !m_fmt_ctx || m_video_stream_idx < 0) {
		return;
	}

	m_playing = true;
	m_play_start_ms = m_current_pos_ms;
	m_play_clock.start();

	// Consume at the display rate. The worker decodes ahead into a bounded
	// queue; this timer only drops frames that are behind the presentation
	// clock, so high-fps clips stay in real time without decoding on the UI.
	int interval_ms = static_cast<int>(std::round(1000.0 / (m_fps > 0 ? m_fps : 60.0)));
	interval_ms = std::clamp(interval_ms, 10, 16);
	m_playback_timer.start(interval_ms);
	if (m_audio_sink) {
		if (m_audio_io && m_audio_sink->state() == QtAudio::SuspendedState) {
			m_audio_sink->resume();
		} else if (!m_audio_io || m_audio_sink->state() == QtAudio::StoppedState) {
			m_audio_io = m_audio_sink->start();
		}
	}

	emit playback_state_changed(true);
}

void NativeVideoPlayer::pause()
{
	if (!m_playing) {
		return;
	}

	m_playing = false;
	m_playback_timer.stop();
	if (m_audio_sink) {
		m_audio_sink->suspend();
	}
	emit playback_state_changed(false);
}

void NativeVideoPlayer::stop()
{
	pause();
	seek(0);
}

void NativeVideoPlayer::seek(qint64 target_ms)
{
	if (!m_fmt_ctx || m_video_stream_idx < 0 || !m_pipeline_thread.joinable()) {
		return;
	}

	target_ms = std::clamp<qint64>(target_ms, 0, m_duration_ms);

	// Invalidate first: a frame/audio packet decoded ahead of the request is
	// dropped instead of appearing at the new position.
	m_seek_generation.fetch_add(1);
	m_seek_in_progress = true;

	// The audio sink and PCM queue belong to the UI thread.
	reset_audio();
	m_audio_start_ms = target_ms;
	m_current_pos_ms = target_ms;

	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_seek_target_ms = target_ms;
		m_seek_requested = true;
	}
	m_pipeline_cv.notify_all();
}

void NativeVideoPlayer::on_seek_frame_ready(uint64_t generation, qint64 pts_ms)
{
	if (generation != m_seek_generation.load()) {
		return;
	}

	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		if (!m_frame_queue.empty()) {
			if (!m_frame_queue.front().image.isNull()) {
				m_current_image = std::move(m_frame_queue.front().image);
			}
			m_frame_queue.pop_front();
		}
	}

	m_seek_in_progress = false;
	const qint64 clamped = m_duration_ms > 0 ? std::clamp(pts_ms, qint64{0}, m_duration_ms)
						 : std::max<qint64>(0, pts_ms);
	m_current_pos_ms = clamped;
	if (m_playing) {
		m_play_start_ms = clamped;
		m_play_clock.restart();
	}
	emit position_changed(clamped);
	emit frame_rendered(clamped);
	emit seek_finished(clamped);
	update();
	m_pipeline_cv.notify_all();
}

bool NativeVideoPlayer::pipeline_seek_cancelled(uint64_t generation) const
{
	return m_pipeline_stop.load() || m_seek_generation.load() != generation;
}

bool NativeVideoPlayer::decode_frame_at(qint64 target_ms, uint64_t generation, QImage &image,
					qint64 &position_ms)
{
	AVStream *st = m_fmt_ctx->streams[m_video_stream_idx];
	const int64_t target_pts = av_rescale_q(target_ms + m_media_start_ms, AVRational{1, 1000}, st->time_base);
	if (av_seek_frame(m_fmt_ctx, m_video_stream_idx, target_pts, AVSEEK_FLAG_BACKWARD) < 0) {
		return false;
	}

	avcodec_flush_buffers(m_v_codec_ctx);
	if (m_a_codec_ctx) {
		avcodec_flush_buffers(m_a_codec_ctx);
	}
	if (m_swr_ctx) {
		swr_close(m_swr_ctx);
		if (swr_init(m_swr_ctx) < 0) {
			swr_free(&m_swr_ctx);
		}
	}
	m_demux_finished = false;
	m_video_draining = false;
	m_video_finished = false;
	av_frame_unref(m_due_frame);

	m_last_video_ms = target_ms;
	qint64 last_ms = target_ms;
	while (!m_video_finished) {
		if (generation != 0 && pipeline_seek_cancelled(generation)) {
			return false;
		}
		int budget = playback_packet_budget;
		if (!read_video_frame(budget, false, generation)) {
			if (budget > 0) break;
			continue;
		}
		last_ms = frame_time_ms(m_raw_frame, m_video_stream_idx, last_ms);
		av_frame_unref(m_due_frame);
		av_frame_move_ref(m_due_frame, m_raw_frame);
		if (last_ms >= target_ms) break;
	}
	const QSize target = decode_target_size();
	if (m_due_frame->data[0] && scale_frame_to_image(m_due_frame, image, target)) {
		position_ms = std::clamp(last_ms, qint64{0},
					 m_duration_ms > 0 ? m_duration_ms : std::max(qint64{0}, last_ms));
	}
	av_frame_unref(m_due_frame);
	return true;
}

bool NativeVideoPlayer::pipeline_decode_frame(QImage &image, qint64 &pts_ms, uint64_t generation)
{
	const QSize target = decode_target_size();
	for (;;) {
		if (pipeline_seek_cancelled(generation)) {
			return false;
		}
		int budget = playback_packet_budget;
		if (read_video_frame(budget, true, generation)) {
			const auto fallback = m_last_video_ms +
				std::max<qint64>(1, std::llround(1000.0 / (m_fps > 0 ? m_fps : 60.0)));
			pts_ms = frame_time_ms(m_raw_frame, m_video_stream_idx, fallback);
			m_last_video_ms = pts_ms;
			QImage scaled;
			if (scale_frame_to_image(m_raw_frame, scaled, target)) {
				image = std::move(scaled);
			}
			return true;
		}
		if (budget > 0) {
			return false;
		}
	}
}

void NativeVideoPlayer::start_pipeline()
{
	stop_pipeline();
	m_pipeline_stop = false;
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_input_eof = false;
		m_seek_requested = false;
		m_frame_queue.clear();
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
	}
	m_pipeline_thread = std::thread(&NativeVideoPlayer::pipeline_loop, this);
}

void NativeVideoPlayer::stop_pipeline()
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_pipeline_stop = true;
		m_seek_requested = false;
		m_seek_generation.fetch_add(1);
	}
	m_pipeline_cv.notify_all();
	if (m_pipeline_thread.joinable()) {
		m_pipeline_thread.join();
	}
	m_seek_in_progress = false;
}

void NativeVideoPlayer::pipeline_loop()
{
	for (;;) {
		bool do_seek = false;
		qint64 target_ms = 0;
		uint64_t generation = 0;
		{
			std::unique_lock<std::mutex> lock(m_pipeline_mutex);
			for (;;) {
				if (m_pipeline_stop.load()) {
					return;
				}
				if (m_seek_requested) {
					do_seek = true;
					target_ms = m_seek_target_ms;
					generation = m_seek_generation.load();
					m_seek_requested = false;
					break;
				}
				const qsizetype pcm_bytes = m_pcm.size() - m_pcm_offset;
				if (!m_input_eof && m_frame_queue.size() < max_queued_frames &&
				    pcm_bytes < audio_queue_limit) {
					generation = m_seek_generation.load();
					break;
				}
				m_pipeline_cv.wait(lock);
			}
		}

		if (do_seek) {
			pipeline_handle_seek(target_ms, generation);
			continue;
		}

		QImage image;
		qint64 pts_ms = 0;
		const bool got_frame = pipeline_decode_frame(image, pts_ms, generation);
		if (pipeline_seek_cancelled(generation)) {
			continue;
		}

		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		if (pipeline_seek_cancelled(generation)) {
			continue;
		}
		if (!got_frame) {
			m_input_eof = true;
			continue;
		}
		m_frame_queue.push_back({std::move(image), pts_ms});
	}
}

void NativeVideoPlayer::pipeline_handle_seek(qint64 target_ms, uint64_t generation)
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_frame_queue.clear();
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = target_ms;
		m_input_eof = false;
	}

	QImage image;
	qint64 position_ms = target_ms;
	decode_frame_at(target_ms, generation, image, position_ms);
	if (pipeline_seek_cancelled(generation)) {
		return;
	}

	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		if (pipeline_seek_cancelled(generation)) {
			return;
		}
		m_frame_queue.push_back({std::move(image), position_ms});
		m_pcm_start_ms = position_ms;
	}

	QMetaObject::invokeMethod(
		this, [this, generation, position_ms]() { on_seek_frame_ready(generation, position_ms); },
		Qt::QueuedConnection);
}

QSize NativeVideoPlayer::decode_target_size()
{
	std::lock_guard<std::mutex> lock(m_pipeline_mutex);
	return m_decode_size.isEmpty() ? QSize(m_width, m_height) : m_decode_size;
}

qint64 NativeVideoPlayer::frame_time_ms(const AVFrame *frame, int stream_index, qint64 fallback) const
{
	const auto pts = frame->best_effort_timestamp;
	return pts == AV_NOPTS_VALUE ? fallback
		: av_rescale_q(pts, m_fmt_ctx->streams[stream_index]->time_base, AVRational{1, 1000}) -
			m_media_start_ms;
}

void NativeVideoPlayer::queue_audio(const AVFrame *frame, uint64_t generation)
{
	if (!m_swr_ctx) return;

	const int capacity = swr_get_out_samples(m_swr_ctx, frame ? frame->nb_samples : 0);
	if (capacity <= 0) return;
	QByteArray pcm(capacity * audio_frame_bytes, Qt::Uninitialized);
	auto *out = reinterpret_cast<uint8_t *>(pcm.data());
	const int samples = swr_convert(m_swr_ctx, &out, capacity,
		frame ? const_cast<const uint8_t **>(frame->extended_data) : nullptr, frame ? frame->nb_samples : 0);
	if (samples <= 0) return;

	const qint64 start_ms = m_audio_start_ms.load();
	const qint64 frame_ms = frame ? frame_time_ms(frame, m_audio_stream_idx, start_ms) : start_ms;
	const auto skip_ms = std::clamp<qint64>(start_ms - frame_ms, 0, 1000LL * samples / audio_sample_rate + 1);
	const auto skip_samples = std::min<qint64>(samples, skip_ms * audio_sample_rate / 1000);
	if (skip_samples == samples) return;

	std::unique_lock<std::mutex> lock(m_pipeline_mutex);
	m_pipeline_cv.wait(lock, [this, generation]() {
		return m_pipeline_stop.load() || m_seek_generation.load() != generation ||
		       (m_pcm.size() - m_pcm_offset) < audio_queue_limit;
	});
	if (m_pipeline_stop.load() || m_seek_generation.load() != generation) {
		return;
	}
	if (m_pcm.size() <= m_pcm_offset) {
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = frame_ms + skip_samples * 1000 / audio_sample_rate;
	}
	m_pcm.append(pcm.constData() + skip_samples * audio_frame_bytes,
		     (samples - skip_samples) * audio_frame_bytes);
}

void NativeVideoPlayer::decode_audio_packet(const AVPacket *packet, uint64_t generation)
{
	if (!m_a_codec_ctx || !m_swr_ctx) return;
	if (avcodec_send_packet(m_a_codec_ctx, packet) < 0) return;

	while (avcodec_receive_frame(m_a_codec_ctx, m_audio_frame) == 0) {
		queue_audio(m_audio_frame, generation);
		av_frame_unref(m_audio_frame);
	}
	if (!packet) {
		queue_audio(nullptr, generation);
	}
}

void NativeVideoPlayer::write_pending_audio()
{
	if (!audio_output_alive() || !m_audio_io) {
		{
			std::lock_guard<std::mutex> lock(m_pipeline_mutex);
			m_pcm.clear();
			m_pcm_offset = 0;
			m_pcm_start_ms = 0;
		}
		m_pipeline_cv.notify_one();
		return;
	}

	std::unique_lock<std::mutex> lock(m_pipeline_mutex);
	const qsizetype remaining = m_pcm.size() - m_pcm_offset;
	if (remaining <= 0) return;
	// A track whose first PTS is later than the video must not be played early.
	// Keep it queued until the presentation clock reaches its first sample.
	if (m_pcm_start_ms > playback_clock_ms() + 5) return;

	const qint64 written = m_audio_io->write(m_pcm.constData() + m_pcm_offset, remaining);
	if (written < 0) {
		m_pcm.clear();
		m_pcm_offset = 0;
		m_pcm_start_ms = 0;
	} else if (written > 0) {
		m_pcm_offset += written;
		if (m_pcm_offset >= m_pcm.size()) {
			m_pcm.clear();
			m_pcm_offset = 0;
			m_pcm_start_ms = 0;
		} else {
			m_pcm_start_ms += written * 1000 / (audio_sample_rate * audio_frame_bytes);
			// Do not let the consumed prefix keep growing in memory.
			if (m_pcm_offset >= 65536 || m_pcm_offset * 2 >= m_pcm.size()) {
				m_pcm.remove(0, m_pcm_offset);
				m_pcm_offset = 0;
			}
		}
	}
	lock.unlock();
	m_pipeline_cv.notify_one();
}

bool NativeVideoPlayer::read_video_frame(int &packet_budget, bool decode_audio, uint64_t generation)
{
	while (!m_video_finished) {
		if (generation != 0 && pipeline_seek_cancelled(generation)) {
			return false;
		}
		const int received = avcodec_receive_frame(m_v_codec_ctx, m_hw_decoding ? m_hw_frame : m_raw_frame);
		if (received == 0) {
			if (m_hw_decoding) {
				av_frame_unref(m_raw_frame);
				if (av_hwframe_transfer_data(m_raw_frame, m_hw_frame, 0) < 0) {
					Logger::warning("PlayTape: D3D11VA frame transfer failed.");
					av_frame_unref(m_hw_frame);
					m_video_finished = true;
					return false;
				}
				m_raw_frame->best_effort_timestamp = m_hw_frame->best_effort_timestamp;
				m_raw_frame->pts = m_hw_frame->pts;
				av_frame_unref(m_hw_frame);
			}
			return true;
		}
		if (received != AVERROR(EAGAIN) || m_video_draining) {
			m_video_finished = true;
			break;
		}
		if (packet_budget <= 0) break;
		--packet_budget;

		if (!m_demux_finished) {
			const int read = av_read_frame(m_fmt_ctx, m_packet);
			if (read == AVERROR(EAGAIN)) break;
			if (read >= 0) {
				int sent = 0;
				if (m_packet->stream_index == m_video_stream_idx) {
					sent = avcodec_send_packet(m_v_codec_ctx, m_packet);
				} else if (decode_audio && m_packet->stream_index == m_audio_stream_idx) {
					decode_audio_packet(m_packet, generation);
				}
				av_packet_unref(m_packet);
				if (sent < 0 && sent != AVERROR_INVALIDDATA) m_video_finished = true;
				continue;
			}
			m_demux_finished = true;
			if (decode_audio) {
				decode_audio_packet(nullptr, generation);
			}
		}
		m_video_draining = avcodec_send_packet(m_v_codec_ctx, nullptr) == 0;
		if (!m_video_draining) m_video_finished = true;
	}
	return false;
}

void NativeVideoPlayer::consume_pipeline(qint64 target_ms)
{
	const bool at_duration = m_duration_ms > 0 && target_ms >= m_duration_ms;
	bool changed = false;
	bool eof = false;
	bool video_empty = false;
	bool pcm_empty = false;
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		while (!m_frame_queue.empty()) {
			QueuedFrame &front = m_frame_queue.front();
			if (!at_duration && front.pts_ms > target_ms) {
				break;
			}
			if (!front.image.isNull()) {
				m_current_image = std::move(front.image);
			}
			m_current_pos_ms = std::max(m_current_pos_ms, front.pts_ms);
			m_frame_queue.pop_front();
			changed = true;
		}
		eof = m_input_eof;
		video_empty = m_frame_queue.empty();
		pcm_empty = m_pcm.size() <= m_pcm_offset;
	}

	if (changed) {
		emit position_changed(m_current_pos_ms);
		emit frame_rendered(m_current_pos_ms);
		update();
	}
	m_pipeline_cv.notify_all();

	if (video_empty && pcm_empty && eof) {
		const bool sink_playing = m_audio_sink && m_audio_sink->state() == QtAudio::ActiveState;
		if (!sink_playing) {
			pause();
			if (m_duration_ms > 0) m_current_pos_ms = m_duration_ms;
			emit position_changed(m_current_pos_ms);
		}
	}
}

void NativeVideoPlayer::on_playback_timer_tick()
{
	if (!m_playing) return;
	// A seek request resets the queues on the worker; consuming them now would
	// display frames from the old position.
	if (m_seek_in_progress.load()) return;

	qint64 target_ms = m_play_start_ms + m_play_clock.elapsed();
	if (m_duration_ms > 0) target_ms = std::min(target_ms, m_duration_ms);
	write_pending_audio();
	consume_pipeline(target_ms);
	// The audio device accepts short writes; a second pass uses the space freed
	// by the first one and keeps low-fps clips from starving the sink.
	write_pending_audio();
}

void NativeVideoPlayer::set_volume(float volume)
{
	m_volume = std::clamp(volume, 0.0f, 1.0f);
	if (m_audio_sink) {
		m_audio_sink->setVolume(m_muted ? 0.0f : m_volume);
	}
}

void NativeVideoPlayer::set_muted(bool muted)
{
	m_muted = muted;
	if (m_audio_sink) {
		m_audio_sink->setVolume(m_muted ? 0.0f : m_volume);
	}
}

void NativeVideoPlayer::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.fillRect(rect(), QColor("#000000"));

	QMutexLocker locker(&m_render_mutex);
	if (m_current_image.isNull()) {
		p.setPen(QColor("#475569"));
		p.setFont(QFont("Segoe UI", 12));
		p.drawText(rect(), Qt::AlignCenter, tr("Brak obrazu"));
		return;
	}

	// Calculate 16:9 letterboxed scaling
	QSize canvas_size = size();
	QSize img_size = m_current_image.size();

	QSize scaled = img_size.scaled(canvas_size, Qt::KeepAspectRatio);
	int x = (canvas_size.width() - scaled.width()) / 2;
	int y = (canvas_size.height() - scaled.height()) / 2;
	QRect target_rect(x, y, scaled.width(), scaled.height());

	// During playback the decoded frame already has the right size, so the
	// common path is a plain blit. Only resize-driven scaling pays for smoothing.
	if (scaled != img_size) {
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
	}
	p.drawImage(target_rect, m_current_image);
}

void NativeVideoPlayer::resizeEvent(QResizeEvent *)
{
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		m_decode_size = render_target_size(true);
	}
	update();
}

} // namespace playtape::frontend
