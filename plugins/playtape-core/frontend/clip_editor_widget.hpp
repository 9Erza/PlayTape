#pragma once

#include <QWidget>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QComboBox>
#include <QProgressBar>
#include <QKeyEvent>

namespace playtape::frontend {

class ClipTimelineWidget;

class ClipEditorWidget : public QWidget {
	Q_OBJECT

public:
	explicit ClipEditorWidget(QWidget *parent = nullptr);
	~ClipEditorWidget() override;

	void load_clip(const QString &file_path);
	void unload_clip();
	const QString &current_clip_path() const { return m_clip_path; }

	// Demo / Presentation helpers
	void set_export_preset_index(int idx);
	void set_trim_range_for_demo(qint64 in_ms, qint64 out_ms);
	void simulate_progress_for_screenshot(int percent);

signals:
	void back_to_library_requested();
	void clip_exported(const QString &new_file_path);

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void showEvent(QShowEvent *event) override;

private slots:
	// Player slots
	void on_play_pause_clicked();
	void on_stop_clicked();
	void on_seek_step(qint64 delta_ms);
	void on_jump_to_in();
	void on_jump_to_out();
	void on_volume_changed(int value);
	void on_mute_toggled();

	// Timeline slots
	void on_mark_in_clicked();
	void on_mark_out_clicked();
	void on_reset_range_clicked();
	void on_timeline_position_changed(qint64 ms);
	void on_timeline_range_changed(qint64 in_ms, qint64 out_ms);
	void on_timeline_seek_requested(qint64 ms);

	// Media player signal handlers
	void on_player_position_changed(qint64 ms);
	void on_player_duration_changed(qint64 ms);
	void on_player_playback_state_changed(QMediaPlayer::PlaybackState state);

	// Export slots
	void on_export_clicked();
	void on_cancel_export_clicked();
	void on_export_progress(int percent, qint64 processed_ms, qint64 total_ms);
	void on_export_completed(bool success, const QString &output_path, const QString &error_message);

private:
	void setup_ui();
	void update_time_display();
	void update_range_display();
	void probe_media_info(const QString &file_path);

	QString m_clip_path;
	qint64 m_duration_ms = 0;
	qint64 m_in_ms = 0;
	qint64 m_out_ms = 0;
	bool m_is_seeking = false;

	// Multimedia
	QMediaPlayer *m_player = nullptr;
	QAudioOutput *m_audio_output = nullptr;
	QVideoWidget *m_video_widget = nullptr;

	// UI Controls
	QPushButton *m_back_btn = nullptr;
	QLabel *m_title_label = nullptr;
	QLabel *m_meta_badge = nullptr;

	QPushButton *m_play_pause_btn = nullptr;
	QPushButton *m_stop_btn = nullptr;
	QPushButton *m_seek_back_btn = nullptr;
	QPushButton *m_seek_fwd_btn = nullptr;
	QPushButton *m_jump_in_btn = nullptr;
	QPushButton *m_jump_out_btn = nullptr;
	QLabel *m_time_label = nullptr;

	QPushButton *m_mute_btn = nullptr;
	QSlider *m_volume_slider = nullptr;

	ClipTimelineWidget *m_timeline = nullptr;
	QPushButton *m_mark_in_btn = nullptr;
	QPushButton *m_mark_out_btn = nullptr;
	QPushButton *m_reset_range_btn = nullptr;
	QLabel *m_range_label = nullptr;

	// Export UI
	QComboBox *m_export_preset_combo = nullptr;
	QComboBox *m_audio_track_combo = nullptr;
	QPushButton *m_export_btn = nullptr;
	QProgressBar *m_export_progress = nullptr;
	QLabel *m_export_status_lbl = nullptr;
	QPushButton *m_export_cancel_btn = nullptr;
};

} // namespace playtape::frontend
