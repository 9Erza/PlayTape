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
	if (m_due_frame) {
		av_frame_free(&m_due_frame);
		m_due_frame = nullptr;
	}
	if (m_pending_frame) {
		av_frame_free(&m_pending_frame);
		m_pending_frame = nullptr;
	}
	m_has_pending_frame = false;
	m_pending_frame_ms = 0;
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
	m_audio_pending.clear();
	m_audio_offset = 0;
	m_audio_pending_start_ms = 0;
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
		m_audio_pending.clear();
		m_audio_offset = 0;
		m_audio_pending_start_ms = 0;
	}
	return m_audio_io != nullptr || m_audio_sink != nullptr;
}

void NativeVideoPlayer::reset_audio()
{
	m_audio_pending.clear();
	m_audio_offset = 0;
	m_audio_pending_start_ms = 0;
	if (m_swr_ctx) {
		swr_close(m_swr_ctx);
		if (swr_init(m_swr_ctx) < 0) {
			swr_free(&m_swr_ctx);
		}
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
		m_v_codec_ctx = avcodec_alloc_context3(v_codec);
		avcodec_parameters_to_context(m_v_codec_ctx, st->codecpar);

		// Enable multi-threaded decoding
		m_v_codec_ctx->thread_count = 4;
		m_v_codec_ctx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;

		if (avcodec_open2(m_v_codec_ctx, v_codec, nullptr) >= 0) {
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
		} else {
			avcodec_free_context(&m_v_codec_ctx);
			m_video_stream_idx = -1;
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
	m_due_frame = av_frame_alloc();
	m_pending_frame = av_frame_alloc();
	m_packet = av_packet_alloc();
	if (!m_raw_frame || !m_audio_frame || !m_due_frame || !m_pending_frame || !m_packet) {
		unload();
		return false;
	}

	emit duration_changed(m_duration_ms);

	// Decode the first frame on the loading thread so the preview is never
	// black and loading does not need to spin an event loop. Later seeks use
	// the worker started below.
	reset_audio();
	m_audio_start_ms = 0;
	QImage first_frame;
	qint64 first_pos = 0;
	decode_frame_at(0, 0, first_frame, first_pos);
	m_current_pos_ms = first_pos;
	m_last_video_ms = first_pos;
	if (!first_frame.isNull()) {
		m_current_image = std::move(first_frame);
	}

	start_seek_worker();
	emit position_changed(first_pos);
	emit frame_rendered(first_pos);
	update();

	return true;
}

void NativeVideoPlayer::unload()
{
	stop_seek_worker();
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

bool NativeVideoPlayer::scale_frame_to_image(AVFrame *frame, QImage &image, bool fit_to_widget)
{
	if (!frame || !m_v_codec_ctx || m_width <= 0 || m_height <= 0) {
		return false;
	}

	const QSize target = render_target_size(fit_to_widget);
	if (target.isEmpty()) {
		return false;
	}

	if (!m_sws_ctx || m_sws_target_size != target) {
		if (m_sws_ctx) {
			sws_freeContext(m_sws_ctx);
			m_sws_ctx = nullptr;
		}
		m_sws_ctx = sws_getContext(m_width, m_height, m_v_codec_ctx->pix_fmt, target.width(),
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

	// Tick fast enough for 60 fps playback, but never decode ahead of the
	// presentation clock: high-fps clips drop frames instead of running in
	// slow motion (and sws/paint work is skipped for dropped frames).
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
	if (!m_fmt_ctx || m_video_stream_idx < 0 || !m_seek_thread.joinable()) {
		return;
	}

	target_ms = std::clamp<qint64>(target_ms, 0, m_duration_ms);

	// The audio queue belongs to the UI thread; drop it before the worker starts
	// so a new request cannot play samples left over from the previous position.
	reset_audio();
	m_audio_start_ms = target_ms;
	m_current_pos_ms = target_ms;

	{
		std::lock_guard<std::mutex> lock(m_seek_mutex);
		m_seek_target_ms = target_ms;
		m_seek_has_request = true;
		m_seek_generation.fetch_add(1);
		m_seek_in_progress = true;
	}
	m_seek_cv.notify_one();
}

bool NativeVideoPlayer::seek_cancelled(uint64_t generation) const
{
	return m_seek_stop.load() || m_seek_generation.load() != generation;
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
	m_demux_finished = false;
	m_video_draining = false;
	m_video_finished = false;
	m_has_pending_frame = false;
	av_frame_unref(m_pending_frame);
	av_frame_unref(m_due_frame);

	m_last_video_ms = target_ms;
	qint64 last_ms = target_ms;
	while (!m_video_finished) {
		if (generation != 0 && seek_cancelled(generation)) {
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
	if (m_due_frame->data[0] && scale_frame_to_image(m_due_frame, image, false)) {
		position_ms = std::clamp(last_ms, qint64{0},
					 m_duration_ms > 0 ? m_duration_ms : std::max(qint64{0}, last_ms));
	}
	av_frame_unref(m_due_frame);
	return true;
}

void NativeVideoPlayer::start_seek_worker()
{
	stop_seek_worker();
	m_seek_stop = false;
	m_seek_has_request = false;
	m_seek_generation.fetch_add(1);
	m_seek_thread = std::thread(&NativeVideoPlayer::seek_worker_loop, this);
}

void NativeVideoPlayer::stop_seek_worker()
{
	{
		std::lock_guard<std::mutex> lock(m_seek_mutex);
		m_seek_stop = true;
		m_seek_has_request = false;
		m_seek_generation.fetch_add(1);
	}
	m_seek_cv.notify_all();
	if (m_seek_thread.joinable()) {
		m_seek_thread.join();
	}
	m_seek_in_progress = false;
}

void NativeVideoPlayer::seek_worker_loop()
{
	for (;;) {
		qint64 target_ms = 0;
		uint64_t generation = 0;
		{
			std::unique_lock<std::mutex> lock(m_seek_mutex);
			m_seek_cv.wait(lock, [this]() { return m_seek_stop.load() || m_seek_has_request; });
			if (m_seek_stop.load()) {
				return;
			}
			target_ms = m_seek_target_ms;
			generation = m_seek_generation.load();
			m_seek_has_request = false;
		}

		QImage image;
		qint64 position_ms = target_ms;
		decode_frame_at(target_ms, generation, image, position_ms);
		if (seek_cancelled(generation)) {
			continue;
		}

		{
			QMutexLocker locker(&m_render_mutex);
			if (seek_cancelled(generation)) {
				continue;
			}
			if (!image.isNull()) {
				m_current_image = std::move(image);
			}
		}

		QMetaObject::invokeMethod(
			this,
			[this, position_ms, generation]() {
				if (generation != m_seek_generation.load()) {
					return;
				}
				m_seek_in_progress = false;
				const qint64 clamped = m_duration_ms > 0
					? std::clamp(position_ms, qint64{0}, m_duration_ms)
					: std::max<qint64>(0, position_ms);
				m_current_pos_ms = clamped;
				m_last_video_ms = clamped;
				if (m_playing) {
					m_play_start_ms = clamped;
					m_play_clock.restart();
				}
				emit position_changed(clamped);
				emit frame_rendered(clamped);
				emit seek_finished(clamped);
				update();
			},
			Qt::QueuedConnection);
	}
}

qint64 NativeVideoPlayer::frame_time_ms(const AVFrame *frame, int stream_index, qint64 fallback) const
{
	const auto pts = frame->best_effort_timestamp;
	return pts == AV_NOPTS_VALUE ? fallback
		: av_rescale_q(pts, m_fmt_ctx->streams[stream_index]->time_base, AVRational{1, 1000}) -
			m_media_start_ms;
}

void NativeVideoPlayer::queue_audio(const AVFrame *frame)
{
	if (!m_swr_ctx || !audio_output_alive()) return;

	const int capacity = swr_get_out_samples(m_swr_ctx, frame ? frame->nb_samples : 0);
	if (capacity <= 0) return;
	QByteArray pcm(capacity * audio_frame_bytes, Qt::Uninitialized);
	auto *out = reinterpret_cast<uint8_t *>(pcm.data());
	const int samples = swr_convert(m_swr_ctx, &out, capacity,
		frame ? const_cast<const uint8_t **>(frame->extended_data) : nullptr, frame ? frame->nb_samples : 0);
	if (samples <= 0) return;

	const qint64 frame_ms = frame ? frame_time_ms(frame, m_audio_stream_idx, m_audio_start_ms) : m_audio_start_ms;
	const auto skip_ms = std::clamp<qint64>(m_audio_start_ms - frame_ms, 0, 1000LL * samples / audio_sample_rate + 1);
	const auto skip_samples = std::min<qint64>(samples, skip_ms * audio_sample_rate / 1000);
	if (skip_samples == samples) return;
	if (m_audio_offset > 0) {
		m_audio_pending.remove(0, m_audio_offset);
		m_audio_offset = 0;
	}
	if (m_audio_pending.isEmpty()) {
		m_audio_pending_start_ms =
			frame_ms + skip_samples * 1000 / audio_sample_rate;
	}
	m_audio_pending.append(pcm.constData() + skip_samples * audio_frame_bytes,
		(samples - skip_samples) * audio_frame_bytes);
}

void NativeVideoPlayer::decode_audio_packet(const AVPacket *packet)
{
	if (!m_a_codec_ctx || !m_swr_ctx) return;
	if (avcodec_send_packet(m_a_codec_ctx, packet) < 0) return;

	while (avcodec_receive_frame(m_a_codec_ctx, m_audio_frame) == 0) {
		queue_audio(m_audio_frame);
		av_frame_unref(m_audio_frame);
	}
	if (!packet) {
		queue_audio(nullptr);
	}
}

void NativeVideoPlayer::write_pending_audio()
{
	if (!audio_output_alive() || !m_audio_io) {
		m_audio_pending.clear();
		m_audio_offset = 0;
		m_audio_pending_start_ms = 0;
		return;
	}
	const auto remaining = m_audio_pending.size() - m_audio_offset;
	if (remaining <= 0) return;
	// A track whose first PTS is later than the video must not be played early.
	// Keep it queued until the presentation clock reaches its first sample.
	if (m_audio_pending_start_ms > playback_clock_ms() + 5) return;

	const qint64 written = m_audio_io->write(m_audio_pending.constData() + m_audio_offset, remaining);
	if (written < 0) {
		m_audio_pending.clear();
		m_audio_offset = 0;
		m_audio_pending_start_ms = 0;
		return;
	}
	if (written == 0) return;
	m_audio_offset += written;
	if (m_audio_offset == m_audio_pending.size()) {
		m_audio_pending.clear();
		m_audio_offset = 0;
		m_audio_pending_start_ms = 0;
	} else {
		m_audio_pending_start_ms +=
			written * 1000 / (audio_sample_rate * audio_frame_bytes);
	}
}

bool NativeVideoPlayer::read_video_frame(int &packet_budget, bool decode_audio, uint64_t seek_generation)
{
	while (!m_video_finished) {
		if (seek_generation != 0 && seek_cancelled(seek_generation)) {
			return false;
		}
		const int received = avcodec_receive_frame(m_v_codec_ctx, m_raw_frame);
		if (received == 0) return true;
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
					decode_audio_packet(m_packet);
				}
				av_packet_unref(m_packet);
				if (sent < 0 && sent != AVERROR_INVALIDDATA) m_video_finished = true;
				if (decode_audio && m_audio_pending.size() - m_audio_offset >= audio_queue_limit) break;
				continue;
			}
			m_demux_finished = true;
			if (decode_audio) {
				decode_audio_packet(nullptr);
			}
		}
		m_video_draining = avcodec_send_packet(m_v_codec_ctx, nullptr) == 0;
		if (!m_video_draining) m_video_finished = true;
	}
	return false;
}

bool NativeVideoPlayer::decode_next_frame(qint64 target_ms)
{
	QMutexLocker locker(&m_render_mutex);
	qint64 due_ms = m_current_pos_ms;
	const bool at_duration = m_duration_ms > 0 && target_ms >= m_duration_ms;
	if (m_has_pending_frame) {
		if (m_pending_frame_ms > target_ms && !at_duration) return true;
		av_frame_move_ref(m_due_frame, m_pending_frame);
		due_ms = m_pending_frame_ms;
		m_has_pending_frame = false;
	}

	int budget = playback_packet_budget;
	while (m_audio_pending.size() - m_audio_offset < audio_queue_limit && read_video_frame(budget)) {
		const auto fallback = m_last_video_ms + std::max<qint64>(1, std::llround(1000.0 / m_fps));
		const qint64 frame_ms = frame_time_ms(m_raw_frame, m_video_stream_idx, fallback);
		m_last_video_ms = frame_ms;
		if (frame_ms > target_ms && !at_duration) {
			av_frame_move_ref(m_pending_frame, m_raw_frame);
			m_pending_frame_ms = frame_ms;
			m_has_pending_frame = true;
			break;
		}
		av_frame_unref(m_due_frame);
		av_frame_move_ref(m_due_frame, m_raw_frame);
		due_ms = frame_ms;
	}

	if (m_due_frame->data[0]) {
		if (scale_frame_to_image(m_due_frame, m_current_image, true)) {
			m_current_pos_ms = std::max(m_current_pos_ms, due_ms);
		}
		av_frame_unref(m_due_frame);
	}
	return !m_video_finished || m_has_pending_frame;
}

void NativeVideoPlayer::on_playback_timer_tick()
{
	if (!m_playing) return;
	// The worker owns the demux/decode state while a seek is in flight; the
	// timer keeps running so playback resumes without a visible gap after it.
	if (m_seek_in_progress.load()) return;

	const auto previous_pos = m_current_pos_ms;
	qint64 target_ms = m_play_start_ms + m_play_clock.elapsed();
	if (m_duration_ms > 0) target_ms = std::min(target_ms, m_duration_ms);
	write_pending_audio();
	const bool video_remaining = decode_next_frame(target_ms);
	write_pending_audio();

	if (m_current_pos_ms != previous_pos) {
		emit position_changed(m_current_pos_ms);
		emit frame_rendered(m_current_pos_ms);
		update();
	}
	const bool sink_playing = m_audio_sink && m_audio_sink->state() == QtAudio::ActiveState;
	if (!video_remaining && m_audio_pending.isEmpty() && !sink_playing) {
		pause();
		if (m_duration_ms > 0) m_current_pos_ms = m_duration_ms;
		emit position_changed(m_current_pos_ms);
	}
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
	update();
}

} // namespace playtape::frontend
