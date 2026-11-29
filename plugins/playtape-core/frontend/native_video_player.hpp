#pragma once

#include <QWidget>
#include <QImage>
#include <QSize>
#include <QTimer>
#include <QByteArray>
#include <QElapsedTimer>
#include <QPointer>
#include <QString>
#include <QMutex>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>

// Forward declarations of FFmpeg C structs
struct AVFormatContext;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;
struct SwrContext;

class QAudioSink;
class QIODevice;

namespace playtape::frontend {

class NativeVideoPlayer : public QWidget {
	Q_OBJECT

public:
	explicit NativeVideoPlayer(QWidget *parent = nullptr);
	// An external sink accepts 48 kHz stereo S16. Its reset() must discard previously buffered PCM.
	NativeVideoPlayer(QIODevice &audio_output, QWidget *parent = nullptr);
	~NativeVideoPlayer() override;

	bool load(const QString &file_path);
	void unload();

	void play();
	void pause();
	void stop();
	// Seek decodes on a worker thread. The UI thread stays responsive; the
	// position, frame and seek_finished signals arrive when the frame is ready.
	void seek(qint64 target_ms);
	bool is_seeking() const { return m_seek_in_progress.load(); }

	bool is_playing() const { return m_playing; }
	qint64 position() const { return m_current_pos_ms; }
	qint64 duration() const { return m_duration_ms; }
	bool has_video() const { return m_video_stream_idx >= 0; }
	bool has_audio() const { return m_audio_stream_idx >= 0; }
	int audio_track_count() const { return m_audio_track_count; }

	int video_width() const { return m_width; }
	int video_height() const { return m_height; }
	double fps() const { return m_fps; }
	QString codec_name() const { return m_codec_name; }

	void set_volume(float volume); // 0.0 .. 1.0
	float volume() const { return m_volume; }

	void set_muted(bool muted);
	bool is_muted() const { return m_muted; }

signals:
	void position_changed(qint64 ms);
	void duration_changed(qint64 ms);
	void playback_state_changed(bool playing);
	void frame_rendered(qint64 ms);
	void seek_finished(qint64 ms);
	void error_occurred(const QString &error_msg);

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

private slots:
	void on_playback_timer_tick();

private:
	bool decode_next_frame(qint64 target_ms);
	bool read_video_frame(int &packet_budget, bool decode_audio = true, uint64_t seek_generation = 0);
	bool decode_frame_at(qint64 target_ms, uint64_t generation, QImage &image, qint64 &position_ms);
	bool seek_cancelled(uint64_t generation) const;
	void start_seek_worker();
	void stop_seek_worker();
	void seek_worker_loop();
	qint64 frame_time_ms(const AVFrame *frame, int stream_index, qint64 fallback) const;
	void decode_audio_packet(const AVPacket *packet);
	void queue_audio(const AVFrame *frame);
	void write_pending_audio();
	void reset_audio();
	qint64 playback_clock_ms() const;
	bool audio_output_alive();
	bool scale_frame_to_image(AVFrame *frame, QImage &image, bool fit_to_widget);
	QSize render_target_size(bool fit_to_widget) const;
	void free_ffmpeg_resources();
	void init_audio_sink();
	void cleanup_audio_sink();

	QString m_file_path;
	qint64 m_duration_ms = 0;
	qint64 m_current_pos_ms = 0;
	int m_width = 0;
	int m_height = 0;
	double m_fps = 60.0;
	QString m_codec_name;
	bool m_playing = false;
	float m_volume = 0.8f;
	bool m_muted = false;

	// FFmpeg components
	AVFormatContext *m_fmt_ctx = nullptr;
	AVCodecContext *m_v_codec_ctx = nullptr;
	AVCodecContext *m_a_codec_ctx = nullptr;
	SwsContext *m_sws_ctx = nullptr;
	SwrContext *m_swr_ctx = nullptr;

	int m_video_stream_idx = -1;
	int m_audio_stream_idx = -1;
	int m_audio_track_count = 0;

	AVFrame *m_raw_frame = nullptr;
	AVFrame *m_audio_frame = nullptr;
	// Playback clock buffers: the frame covering the clock (due) and the first
	// frame ahead of it (pending). This lets high-fps clips drop display work
	// without reading the stream backwards or playing faster than real time.
	AVFrame *m_due_frame = nullptr;
	AVFrame *m_pending_frame = nullptr;
	qint64 m_pending_frame_ms = 0;
	bool m_has_pending_frame = false;
	AVPacket *m_packet = nullptr;
	bool m_demux_finished = false;
	bool m_video_finished = false;
	bool m_video_draining = false;
	qint64 m_media_start_ms = 0;
	qint64 m_last_video_ms = 0;

	// The RGB frame is scaled straight to the widget size instead of the full
	// video resolution. A 4K frame used to cost a 33 MB copy plus a 4K smooth
	// scale in paintEvent on every tick, which is what made the player stutter.
	QSize m_sws_target_size;

	QImage m_current_image;
	mutable QMutex m_render_mutex;

	// Audio output
	QPointer<QIODevice> m_external_audio;
	QByteArray m_audio_pending;
	qsizetype m_audio_offset = 0;
	qint64 m_audio_start_ms = 0;
	qint64 m_audio_pending_start_ms = 0;
	QAudioSink *m_audio_sink = nullptr;
	QIODevice *m_audio_io = nullptr;

	QTimer m_playback_timer;
	qint64 m_play_start_ms = 0;
	QElapsedTimer m_play_clock;

	// PERF-01: the seek decode runs on a worker thread. Only that thread touches
	// the demux/decode state while a request is in flight; the UI thread reads
	// the finished QImage under m_render_mutex.
	std::thread m_seek_thread;
	std::mutex m_seek_mutex;
	std::condition_variable m_seek_cv;
	std::atomic<bool> m_seek_stop{false};
	std::atomic<bool> m_seek_in_progress{false};
	std::atomic<uint64_t> m_seek_generation{0};
	bool m_seek_has_request = false;
	qint64 m_seek_target_ms = 0;
};

} // namespace playtape::frontend
