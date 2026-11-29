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
#include <QDateTime>
#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <algorithm>

namespace playtape::frontend {

NativeVideoPlayer::NativeVideoPlayer(QWidget *parent)
	: QWidget(parent)
{
	setAttribute(Qt::WA_OpaquePaintEvent, true);
	setStyleSheet("background-color: #000000;");
	setMinimumHeight(240);

	connect(&m_playback_timer, &QTimer::timeout, this, &NativeVideoPlayer::on_playback_timer_tick);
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

	QAudioFormat format;
	format.setSampleRate(48000);
	format.setChannelCount(2);
	format.setSampleFormat(QAudioFormat::Int16);

	auto device = QMediaDevices::defaultAudioOutput();
	m_audio_sink = new QAudioSink(device, format, this);
	m_audio_sink->setVolume(m_muted ? 0.0f : m_volume);
	m_audio_io = m_audio_sink->start();

	// Setup SwrContext for audio conversion to 48kHz Stereo 16-bit PCM
	AVChannelLayout out_ch_layout;
	av_channel_layout_default(&out_ch_layout, 2);

	int ret = swr_alloc_set_opts2(&m_swr_ctx,
	                              &out_ch_layout,
	                              AV_SAMPLE_FMT_S16,
	                              48000,
	                              &m_a_codec_ctx->ch_layout,
	                              m_a_codec_ctx->sample_fmt,
	                              m_a_codec_ctx->sample_rate,
	                              0, nullptr);
	if (ret >= 0 && m_swr_ctx) {
		swr_init(m_swr_ctx);
	}
}

void NativeVideoPlayer::cleanup_audio_sink()
{
	if (m_audio_sink) {
		m_audio_sink->stop();
		delete m_audio_sink;
		m_audio_sink = nullptr;
		m_audio_io = nullptr;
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

	emit duration_changed(m_duration_ms);

	// Immediately decode the first frame so the preview is NEVER black!
	seek(0);

	return true;
}

void NativeVideoPlayer::unload()
{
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
	uint8_t *dst_data[4] = {scaled.bits(), nullptr, nullptr, nullptr};
	int dst_linesize[4] = {static_cast<int>(scaled.bytesPerLine()), 0, 0, 0};
	sws_scale(m_sws_ctx, frame->data, frame->linesize, 0, m_height, dst_data, dst_linesize);
	image = scaled;
	return true;
}

void NativeVideoPlayer::play()
{
	if (m_playing || !m_fmt_ctx || m_video_stream_idx < 0) {
		return;
	}

	m_playing = true;
	m_play_start_ms = m_current_pos_ms;
	m_play_start_epoch_ms = QDateTime::currentMSecsSinceEpoch();

	// Tick fast enough for 60 fps playback, but never decode ahead of the
	// presentation clock: high-fps clips drop frames instead of running in
	// slow motion (and sws/paint work is skipped for dropped frames).
	int interval_ms = static_cast<int>(std::round(1000.0 / (m_fps > 0 ? m_fps : 60.0)));
	interval_ms = std::clamp(interval_ms, 10, 16);
	m_playback_timer.start(interval_ms);
	if (m_audio_sink) {
		m_audio_sink->resume();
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
	if (!m_fmt_ctx || m_video_stream_idx < 0) {
		return;
	}

	target_ms = std::clamp<qint64>(target_ms, 0, m_duration_ms);

	QMutexLocker locker(&m_render_mutex);

	AVStream *st = m_fmt_ctx->streams[m_video_stream_idx];
	int64_t target_pts = av_rescale_q(target_ms, AVRational{1, 1000}, st->time_base);

	av_seek_frame(m_fmt_ctx, m_video_stream_idx, target_pts, AVSEEK_FLAG_BACKWARD);
	if (m_v_codec_ctx) avcodec_flush_buffers(m_v_codec_ctx);
	if (m_a_codec_ctx) avcodec_flush_buffers(m_a_codec_ctx);
	m_has_pending_frame = false;
	if (m_pending_frame) av_frame_unref(m_pending_frame);
	if (m_due_frame) av_frame_unref(m_due_frame);

	m_current_pos_ms = target_ms;

	// Decode from the preceding keyframe until we reach or pass target_ms. Only the
	// frame we stop on is converted to RGB; if the stream ends first, the last decoded
	// frame is shown. (Previously the keyframe itself was accepted, so seeks landed up to
	// a whole GOP early.)
	AVFrame *last_frame = av_frame_alloc();
	bool have_last = false;
	int64_t last_ms = target_ms;
	bool reached = false;
	while (!reached && av_read_frame(m_fmt_ctx, m_packet) >= 0) {
		if (m_packet->stream_index == m_video_stream_idx) {
			if (avcodec_send_packet(m_v_codec_ctx, m_packet) == 0) {
				while (avcodec_receive_frame(m_v_codec_ctx, m_raw_frame) == 0) {
					const int64_t frame_ms = (m_raw_frame->pts != AV_NOPTS_VALUE)
						? av_rescale_q(m_raw_frame->pts, st->time_base, AVRational{1, 1000})
						: target_ms;
					if (last_frame) {
						av_frame_unref(last_frame);
						av_frame_move_ref(last_frame, m_raw_frame);
						have_last = true;
					}
					last_ms = frame_ms;
					if (frame_ms >= target_ms) {
						reached = true;
						break;
					}
				}
			}
		}
		av_packet_unref(m_packet);
	}

	if (have_last) {
		QImage image;
		// Paused/seeking frames stay at video resolution so resizing the
		// player while paused does not show a soft, pre-scaled image.
		if (scale_frame_to_image(last_frame, image, false)) {
			m_current_image = image;
			m_current_pos_ms = last_ms;
		}
	}
	av_frame_free(&last_frame);

	locker.unlock();

	// Keyboard and slider seeks can happen during playback; re-anchor the
	// presentation clock at the new position instead of racing towards the
	// old target.
	if (m_playing) {
		m_play_start_ms = m_current_pos_ms;
		m_play_start_epoch_ms = QDateTime::currentMSecsSinceEpoch();
	}

	emit position_changed(m_current_pos_ms);
	emit frame_rendered(m_current_pos_ms);
	update();
}

bool NativeVideoPlayer::decode_next_frame(qint64 target_ms)
{
	if (!m_fmt_ctx || m_video_stream_idx < 0) return false;

	QMutexLocker locker(&m_render_mutex);

	AVStream *v_st = m_fmt_ctx->streams[m_video_stream_idx];
	bool have_frame = false;
	bool have_due = false;
	qint64 due_frame_ms = m_current_pos_ms;

	// A frame decoded ahead of the presentation clock waits here until due.
	if (m_has_pending_frame) {
		// At the end of the clip consume the buffered frame even if its
		// timestamp is a fraction past the container duration.
		if (m_pending_frame_ms > target_ms && target_ms < m_duration_ms) {
			return true;
		}
		QImage image;
		if (scale_frame_to_image(m_pending_frame, image, true)) {
			m_current_image = image;
			m_current_pos_ms = m_pending_frame_ms;
		}
		m_has_pending_frame = false;
		av_frame_unref(m_pending_frame);
		return true;
	}

	int decoded_frames = 0;
	while (av_read_frame(m_fmt_ctx, m_packet) >= 0) {
		if (m_packet->stream_index == m_video_stream_idx) {
			if (avcodec_send_packet(m_v_codec_ctx, m_packet) == 0) {
				while (avcodec_receive_frame(m_v_codec_ctx, m_raw_frame) == 0) {
					++decoded_frames;
					const qint64 frame_ms = (m_raw_frame->pts != AV_NOPTS_VALUE)
						? av_rescale_q(m_raw_frame->pts, v_st->time_base, AVRational{1, 1000})
						: due_frame_ms;
					if (frame_ms <= target_ms) {
						// Keep only the newest frame that is due. Earlier ones
						// were decoded as references and need no sws/paint work.
						av_frame_unref(m_due_frame);
						av_frame_move_ref(m_due_frame, m_raw_frame);
						due_frame_ms = frame_ms;
						have_due = true;
					} else {
						// First frame ahead of the clock; show it on a later
						// tick when the clock actually reaches it.
						av_frame_unref(m_pending_frame);
						av_frame_move_ref(m_pending_frame, m_raw_frame);
						m_pending_frame_ms = frame_ms;
						m_has_pending_frame = true;
						break;
					}
					if (decoded_frames >= 60) {
						break;
					}
				}
			}
		} else if (m_packet->stream_index == m_audio_stream_idx && m_a_codec_ctx && m_audio_io && !m_muted) {
			// Process audio
			if (avcodec_send_packet(m_a_codec_ctx, m_packet) == 0 && m_audio_frame) {
				while (avcodec_receive_frame(m_a_codec_ctx, m_audio_frame) == 0) {
					if (m_swr_ctx && m_audio_frame->nb_samples > 0) {
						int max_out_samples = swr_get_out_samples(m_swr_ctx, m_audio_frame->nb_samples);
						QByteArray pcm_buf;
						pcm_buf.resize(max_out_samples * 2 * sizeof(int16_t)); // Stereo 16-bit

						uint8_t *out_data[1] = { reinterpret_cast<uint8_t *>(pcm_buf.data()) };
						int converted = swr_convert(m_swr_ctx, out_data, max_out_samples,
									    (const uint8_t **)m_audio_frame->data,
									    m_audio_frame->nb_samples);
						if (converted > 0) {
							int bytes = converted * 2 * sizeof(int16_t);
							m_audio_io->write(pcm_buf.constData(), bytes);
						}
					}
				}
				av_frame_unref(m_audio_frame);
			}
		}

		av_packet_unref(m_packet);
		if (m_has_pending_frame || decoded_frames >= 60) break;
	}

	if (have_due) {
		QImage image;
		if (scale_frame_to_image(m_due_frame, image, true)) {
			m_current_image = image;
			m_current_pos_ms = due_frame_ms;
			have_frame = true;
		}
		av_frame_unref(m_due_frame);
	}

	// true while a buffered frame is still waiting for its clock; false only
	// when the stream really ended and nothing is left to show.
	return have_frame || m_has_pending_frame;
}

void NativeVideoPlayer::on_playback_timer_tick()
{
	if (!m_playing) return;

	const qint64 now = QDateTime::currentMSecsSinceEpoch();
	qint64 target_ms = m_play_start_ms + (now - m_play_start_epoch_ms);
	if (m_duration_ms > 0) {
		target_ms = std::min(target_ms, m_duration_ms);
	}

	if (!decode_next_frame(target_ms)) {
		// End of clip reached
		pause();
		if (m_duration_ms > 0) {
			m_current_pos_ms = m_duration_ms;
		}
		emit position_changed(m_current_pos_ms);
		return;
	}

	emit position_changed(m_current_pos_ms);
	emit frame_rendered(m_current_pos_ms);
	update();

	// If the decoder cannot keep up (software 4K AV1 on a loaded machine),
	// re-anchor the presentation clock so lag does not grow without bound.
	if (target_ms - m_current_pos_ms > 250) {
		m_play_start_ms = m_current_pos_ms;
		m_play_start_epoch_ms = now;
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
