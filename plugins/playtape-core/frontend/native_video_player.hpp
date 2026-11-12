#pragma once

#include <QWidget>
#include <QImage>
#include <QTimer>
#include <QString>
#include <QMutex>
#include <cstdint>
#include <memory>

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
	~NativeVideoPlayer() override;

	bool load(const QString &file_path);
	void unload();

	void play();
	void pause();
	void stop();
	void seek(qint64 target_ms);

	bool is_playing() const { return m_playing; }
	qint64 position() const { return m_current_pos_ms; }
	qint64 duration() const { return m_duration_ms; }
	bool has_video() const { return m_video_stream_idx >= 0; }
	bool has_audio() const { return m_audio_stream_idx >= 0; }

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
	void error_occurred(const QString &error_msg);

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

private slots:
	void on_playback_timer_tick();

private:
	bool decode_next_frame(bool is_seek = false);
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

	AVFrame *m_raw_frame = nullptr;
	AVFrame *m_rgb_frame = nullptr;
	AVPacket *m_packet = nullptr;

	uint8_t *m_rgb_buffer = nullptr;
	int m_rgb_buffer_size = 0;

	QImage m_current_image;
	mutable QMutex m_render_mutex;

	// Audio output
	QAudioSink *m_audio_sink = nullptr;
	QIODevice *m_audio_io = nullptr;

	QTimer m_playback_timer;
	qint64 m_last_tick_epoch_ms = 0;
};

} // namespace playtape::frontend
