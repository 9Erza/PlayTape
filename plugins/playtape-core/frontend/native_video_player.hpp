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
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

// Forward declarations of FFmpeg C structs
struct AVFormatContext;
struct AVCodec;
struct AVStream;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct AVBufferRef;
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
	// Seek decodes on the pipeline worker. The UI stays responsive; the frame
	// arrives through position_changed / frame_rendered / seek_finished.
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
	bool hardware_decoding() const { return m_hw_decoding; }

	void set_volume(float volume); // 0.0 .. 1.0
	float volume() const { return m_volume; }

	void set_muted(bool muted);
	// What surrounds the picture: the colour of the letterbox and how round the picture's corners are.
	void set_frame_style(const QColor &letterbox, int corner_radius);
	bool is_muted() const { return m_muted; }

	// Tests/tour: never open the default output device; decode runs, PCM is discarded.
	static void set_test_mode(bool on);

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
	struct QueuedFrame {
		QImage image;
		qint64 pts_ms = 0;
	};

	// native_video_player_open.cpp: opening a file
	bool open_input(const QString &file_path);
	void read_container_info();
	void open_video_stream();
	bool alloc_video_context(const AVCodec *codec, const AVStream *stream);
	bool try_open_hw_video(const AVStream *stream, const AVCodec *&codec);
	bool open_software_video(const AVStream *stream, const AVCodec *codec);
	void read_video_properties(const AVStream *stream, const AVCodec *codec);
	void open_audio_stream();
	bool allocate_frames();
	void show_first_frame();
#ifdef _WIN32
	bool start_hw_decoder(const AVStream *stream, const AVCodec *hw_codec, int hw_pix_fmt);
	void discard_failed_hw_decoder();
#endif
	void reset_stream_state();
	void clear_pcm();
	void clear_pcm_locked();

	// native_video_player_pipeline.cpp: worker-side decoding
	enum class WorkKind { Stop, Seek, Decode };
	enum class FrameRead { Got, Retry, End };
	bool queues_have_room() const;
	bool decoder_exhausted(int received) const;
	bool superseded(uint64_t generation) const;
	bool has_video_size() const { return m_width > 0 && m_height > 0; }
	bool can_scale(const AVFrame *frame, const QSize &target) const;
	FrameRead next_video_frame(bool decode_audio, uint64_t generation);
	bool take_pipeline_frame(QImage &image, qint64 &pts_ms, const QSize &target);
	void pipeline_decode_step(uint64_t generation);
	WorkKind wait_for_work(qint64 &target_ms, uint64_t &generation);
	bool seek_input(qint64 target_ms);
	void flush_decoders();
	bool decode_until(qint64 target_ms, uint64_t generation, qint64 &last_ms);
	void take_due_image(QImage &image, qint64 &position_ms, qint64 last_ms);
	bool finish_received_frame();
	bool transfer_hw_frame();
	bool feed_decoder(bool decode_audio, uint64_t generation);
	void dispatch_packet(bool decode_audio, uint64_t generation);
	void begin_video_drain();
	struct PcmChunk {
		QByteArray data;
		int samples = 0;
		qint64 skip_samples = 0; // leading samples that lie before the seek target
		qint64 frame_ms = 0;
	};
	bool convert_audio(const AVFrame *frame, PcmChunk &chunk);
	void append_pcm(const PcmChunk &chunk, uint64_t generation);
	bool ensure_scaler(const AVFrame *frame, const QSize &target);

	// UI-thread side
	void start_audio_output();
	void consume_written_pcm(qint64 written);
	bool take_due_frames(qint64 target_ms, bool at_duration);
	void pause_if_playback_ended();

	bool has_open_video() const { return m_fmt_ctx && m_video_stream_idx >= 0; }
	void consume_pipeline(qint64 target_ms);
	bool decode_frame_at(qint64 target_ms, uint64_t generation, QImage &image, qint64 &position_ms);
	bool pipeline_decode_frame(QImage &image, qint64 &pts_ms, uint64_t generation);
	bool read_video_frame(int &packet_budget, bool decode_audio, uint64_t generation);
	void start_pipeline();
	void stop_pipeline();
	void pipeline_loop();
	void pipeline_handle_seek(qint64 target_ms, uint64_t generation);
	void on_seek_frame_ready(uint64_t generation, qint64 pts_ms);
	bool pipeline_seek_cancelled(uint64_t generation) const;

	qint64 frame_time_ms(const AVFrame *frame, int stream_index, qint64 fallback) const;
	void decode_audio_packet(const AVPacket *packet, uint64_t generation);
	void queue_audio(const AVFrame *frame, uint64_t generation);
	void write_pending_audio();
	void reset_audio();
	qint64 playback_clock_ms() const;
	bool audio_output_alive();
	bool scale_frame_to_image(AVFrame *frame, QImage &image, const QSize &target);
	QSize render_target_size(bool fit_to_widget) const;
	QSize decode_target_size();
	void free_ffmpeg_resources();
	void init_audio_sink();
	void create_default_audio_sink();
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

	// FFmpeg components. After load() they are owned by the pipeline worker.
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
	AVFrame *m_hw_frame = nullptr;
	// D3D11VA (PERF-02): hardware decode into a GPU frame, transferred to
	// m_raw_frame for scaling/painting. Falls back to software silently.
	AVBufferRef *m_hw_device_ctx = nullptr;
	bool m_hw_decoding = false;
	int m_hw_pix_fmt = -1;
	// Seek candidate: the last frame at/before the target, or the first one after it.
	AVFrame *m_due_frame = nullptr;
	AVPacket *m_packet = nullptr;
	bool m_demux_finished = false;
	bool m_video_finished = false;
	bool m_video_draining = false;
	qint64 m_media_start_ms = 0;
	qint64 m_last_video_ms = 0;

	// The worker decodes to the widget size. Resizes just change the size of
	// subsequently decoded frames; paint handles any difference.
	QSize m_sws_target_size;

	QImage m_current_image;
	QColor m_letterbox = Qt::black;
	int m_corner_radius = 0;
	mutable QMutex m_render_mutex;

	// PERF-01b: demux, video and audio decoding run on one worker thread. It
	// produces a bounded frame queue and a bounded PCM queue; the UI timer only
	// consumes them according to the presentation clock.
	std::thread m_pipeline_thread;
	std::mutex m_pipeline_mutex;
	std::condition_variable m_pipeline_cv;
	std::atomic<bool> m_pipeline_stop{false};
	std::atomic<bool> m_seek_in_progress{false};
	std::atomic<uint64_t> m_seek_generation{0};
	std::atomic<qint64> m_audio_start_ms{0};
	bool m_seek_requested = false;
	qint64 m_seek_target_ms = 0;
	std::deque<QueuedFrame> m_frame_queue;
	bool m_input_eof = false;
	QSize m_decode_size;

	// PCM queue shared with the worker: 48 kHz stereo S16.
	QByteArray m_pcm;
	qsizetype m_pcm_offset = 0;
	qint64 m_pcm_start_ms = 0;

	// Audio output (UI thread only)
	static bool s_test_mode;
	QPointer<QIODevice> m_external_audio;
	QAudioSink *m_audio_sink = nullptr;
	QIODevice *m_audio_io = nullptr;

	QTimer m_playback_timer;
	qint64 m_play_start_ms = 0;
	QElapsedTimer m_play_clock;
};

} // namespace playtape::frontend
