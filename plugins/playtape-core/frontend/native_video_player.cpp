#include "native_video_player.hpp"
#include "tr_text.hpp"
#include "native_video_player_internal.hpp"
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
#include <QPainterPath>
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

NativeVideoPlayer::NativeVideoPlayer(QIODevice &audio_output, QWidget *parent)
	: NativeVideoPlayer(parent)
{
	m_external_audio = &audio_output;
}

NativeVideoPlayer::~NativeVideoPlayer()
{
	unload();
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
		clear_pcm();
	}
	return m_audio_io != nullptr || m_audio_sink != nullptr;
}

bool NativeVideoPlayer::s_test_mode = false;

void NativeVideoPlayer::set_test_mode(bool on)
{
	s_test_mode = on;
}

void NativeVideoPlayer::reset_audio()
{
	clear_pcm();
	if (m_audio_sink) {
		m_audio_sink->reset();
		m_audio_io = m_playing ? m_audio_sink->start() : nullptr;
	} else if (m_external_audio) {
		m_external_audio->reset();
	}
}

void NativeVideoPlayer::play()
{
	if (m_playing || !has_open_video()) return;

	m_playing = true;
	m_play_start_ms = m_current_pos_ms;
	m_play_clock.start();

	// Consume at the display rate. The worker decodes ahead into a bounded
	// queue; this timer only drops frames that are behind the presentation
	// clock, so high-fps clips stay in real time without decoding on the UI.
	int interval_ms = static_cast<int>(std::round(1000.0 / (m_fps > 0 ? m_fps : 60.0)));
	interval_ms = std::clamp(interval_ms, 10, 16);
	m_playback_timer.start(interval_ms);
	start_audio_output();

	emit playback_state_changed(true);
}

// Resumes a suspended sink, or starts a fresh one when it was stopped or never started.
void NativeVideoPlayer::start_audio_output()
{
	if (!m_audio_sink) return;
	if (m_audio_io && m_audio_sink->state() == QtAudio::SuspendedState) {
		m_audio_sink->resume();
	} else if (!m_audio_io || m_audio_sink->state() == QtAudio::StoppedState) {
		m_audio_io = m_audio_sink->start();
	}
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
	if (!has_open_video() || !m_pipeline_thread.joinable()) return;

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

// Called with m_pipeline_mutex held after the sink took `written` bytes of the PCM queue.
void NativeVideoPlayer::consume_written_pcm(qint64 written)
{
	if (written < 0) {
		clear_pcm_locked();
		return;
	}
	if (written == 0) return;

	m_pcm_offset += written;
	if (m_pcm_offset >= m_pcm.size()) {
		clear_pcm_locked();
		return;
	}
	m_pcm_start_ms += written * 1000 / (video::audio_sample_rate * video::audio_frame_bytes);
	// Do not let the consumed prefix keep growing in memory.
	if (m_pcm_offset >= 65536 || m_pcm_offset * 2 >= m_pcm.size()) {
		m_pcm.remove(0, m_pcm_offset);
		m_pcm_offset = 0;
	}
}

void NativeVideoPlayer::write_pending_audio()
{
	if (!audio_output_alive() || !m_audio_io) {
		clear_pcm();
		m_pipeline_cv.notify_one();
		return;
	}

	std::unique_lock<std::mutex> lock(m_pipeline_mutex);
	const qsizetype remaining = m_pcm.size() - m_pcm_offset;
	if (remaining <= 0) return;
	// A track whose first PTS is later than the video must not be played early.
	// Keep it queued until the presentation clock reaches its first sample.
	if (m_pcm_start_ms > playback_clock_ms() + 5) return;

	consume_written_pcm(m_audio_io->write(m_pcm.constData() + m_pcm_offset, remaining));
	lock.unlock();
	m_pipeline_cv.notify_one();
}

// Moves every queued frame that is due into the displayed image (m_pipeline_mutex held);
// returns whether the picture changed.
bool NativeVideoPlayer::take_due_frames(qint64 target_ms, bool at_duration)
{
	bool changed = false;
	while (!m_frame_queue.empty()) {
		QueuedFrame &front = m_frame_queue.front();
		if (!at_duration && front.pts_ms > target_ms) break;
		if (!front.image.isNull()) m_current_image = std::move(front.image);
		m_current_pos_ms = std::max(m_current_pos_ms, front.pts_ms);
		m_frame_queue.pop_front();
		changed = true;
	}
	return changed;
}

// Everything decoded was shown and played: stop, unless the sink still has audio to finish.
void NativeVideoPlayer::pause_if_playback_ended()
{
	const bool sink_playing = m_audio_sink && m_audio_sink->state() == QtAudio::ActiveState;
	if (sink_playing) return;
	pause();
	if (m_duration_ms > 0) m_current_pos_ms = m_duration_ms;
	emit position_changed(m_current_pos_ms);
}

void NativeVideoPlayer::consume_pipeline(qint64 target_ms)
{
	const bool at_duration = m_duration_ms > 0 && target_ms >= m_duration_ms;
	bool changed = false;
	bool drained = false;
	{
		std::lock_guard<std::mutex> lock(m_pipeline_mutex);
		changed = take_due_frames(target_ms, at_duration);
		drained = m_input_eof && m_frame_queue.empty() && m_pcm.size() <= m_pcm_offset;
	}

	if (changed) {
		emit position_changed(m_current_pos_ms);
		emit frame_rendered(m_current_pos_ms);
		update();
	}
	m_pipeline_cv.notify_all();
	if (drained) pause_if_playback_ended();
}

void NativeVideoPlayer::on_playback_timer_tick()
{
	if (window() && window()->isMinimized()) {
		pause(); // minimized window: stop decoding/rendering instead of burning CPU off-screen
		return;
	}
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
	p.fillRect(rect(), m_letterbox);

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
	if (m_corner_radius > 0) {
		QPainterPath corners;
		corners.addRoundedRect(target_rect, m_corner_radius, m_corner_radius);
		p.setClipPath(corners);
	}
	p.drawImage(target_rect, m_current_image);
}

void NativeVideoPlayer::set_frame_style(const QColor &letterbox, int corner_radius)
{
	m_letterbox = letterbox;
	m_corner_radius = corner_radius;
	update();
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
