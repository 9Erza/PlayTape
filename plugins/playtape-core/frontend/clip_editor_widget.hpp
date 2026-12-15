#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QComboBox>
#include <QProgressBar>
#include <QKeyEvent>
#include <QIcon>
#include "native_video_player.hpp"
#include "playtape/logic/editor_keys.hpp"

class QButtonGroup;
class QFrame;
class QStackedWidget;
class QHBoxLayout;
class QVBoxLayout;

namespace playtape::core {
struct ClipExportOptions;
struct ClipMetadata;
} // namespace playtape::core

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
	const QString &title() const { return m_clip_title; }
	ClipTimelineWidget *timeline() const { return m_timeline; }

	// Demo / Presentation helpers
	void set_export_preset_index(int idx);
	void set_trim_range_for_demo(qint64 in_ms, qint64 out_ms);
	void simulate_progress_for_screenshot(int percent);
	void simulate_export_idle_for_screenshot();
	void simulate_export_error_for_screenshot();

signals:
	void back_to_library_requested();
	void clip_exported(const QString &new_file_path);

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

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
	void on_player_playback_state_changed(bool playing);
	void on_player_error_occurred(const QString &err);

	// Export slots
	void on_export_clicked();
	void on_retry_export_clicked();
	void on_cancel_export_clicked();
	void on_export_progress(int percent, qint64 processed_ms, qint64 total_ms);
	void on_export_failed(int failure_kind, const QString &detail, bool retryable);
	void on_export_completed(bool success, const QString &output_path, const QString &error_message);

private:
	qint64 m_frame_ms = 17; // ED-01: one frame at the clip's FPS (default 60 FPS)
	// What the export panel is showing.
	enum class ExportState { Idle, Busy, Done, Failed, Note };

	// UI construction (clip_editor_widget_build.cpp, clip_editor_widget_inspector.cpp)
	void setup_ui();
	void build_header(QVBoxLayout *root);
	void build_screen(QHBoxLayout *workbench);
	QPushButton *add_transport_button(QHBoxLayout *row, const QIcon &icon, const QString &tooltip);
	void build_transport(QHBoxLayout *row);
	void build_volume_controls(QHBoxLayout *row);
	void build_zoom_controls(QHBoxLayout *row);
	void build_timeline_panel(QVBoxLayout *root);
	void build_inspector(QHBoxLayout *workbench);
	void build_trim_section(QVBoxLayout *layout, QWidget *inspector);
	void build_marker_section(QVBoxLayout *layout, QWidget *inspector);
	void build_preset_choice(QVBoxLayout *layout, QWidget *inspector);
	void build_export_section(QVBoxLayout *layout, QWidget *inspector);
	void build_result_buttons(QVBoxLayout *layout, QWidget *card);
	void build_export_card(QVBoxLayout *layout, QWidget *actions);
	void build_export_actions(QVBoxLayout *container, QWidget *frame);
	void finish_setup();
	void set_export_state(ExportState state);
	void on_preset_changed(int index);
	void fit_width(int width);

	// Playback and keys
	void perform_key_action(const logic::EditorKeyResult &result);
	void perform_transport_action(const logic::EditorKeyResult &result);
	void perform_edit_action(logic::EditorAction action);
	qint64 key_step_ms(const logic::EditorKeyResult &result) const;
	QString media_badge_text() const;
	void apply_smart_clip_info(const QString &file_path, qint64 duration_ms);
	void update_marker_button();
	void prepare_timeline_for_clip(const QString &file_path, qint64 duration_ms);
	QString export_estimate_text() const;

	// Export (clip_editor_widget_export.cpp)
	bool export_preconditions_met();
	bool fill_preset_options(core::ClipExportOptions &options);
	void begin_export_ui();
	void show_export_success(const QString &output_path);
	void show_export_failure(const QString &error_message);

	void update_controls();
	void update_time_display();
	void update_range_display();
	void update_media_badge_from_player();

	QString m_clip_path;
	qint64 m_duration_ms = 0;
	qint64 m_in_ms = 0;
	qint64 m_out_ms = 0;
	bool m_is_seeking = false;

	// Native FFmpeg Player
	NativeVideoPlayer *m_native_player = nullptr;
	QStackedWidget *m_preview_stack = nullptr;
	QLabel *m_preview_empty = nullptr;
	QWidget *m_transport = nullptr;
	QWidget *m_timeline_panel = nullptr;
	QWidget *m_inspector = nullptr;
	QLabel *m_keys_hint = nullptr;
	QLabel *m_original_note = nullptr;
	QLabel *m_time_badge = nullptr;
	QLabel *m_zoom_icon = nullptr;
	QSlider *m_zoom_slider = nullptr;
	QWidget *m_marker_section = nullptr;
	QWidget *m_preset_radios = nullptr;
	QButtonGroup *m_preset_group = nullptr;
	QFrame *m_export_card = nullptr;
	QPushButton *m_folder_btn = nullptr;
	QString m_clip_title;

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
	QPushButton *m_marker_btn = nullptr;
	qint64 m_marker_ms = -1;
	QLabel *m_estimate_label = nullptr;
	QPushButton *m_preview_range_btn = nullptr;
	bool m_export_running = false;
	bool m_cancel_requested = false;
	int m_last_failure_kind = 0;
	bool m_last_failure_retryable = false;
	QString m_exported_path;

	// Export UI
	QComboBox *m_export_preset_combo = nullptr;
	QComboBox *m_audio_track_combo = nullptr;
	QPushButton *m_export_btn = nullptr;
	QProgressBar *m_export_progress = nullptr;
	QLabel *m_export_status_lbl = nullptr;
	QPushButton *m_export_cancel_btn = nullptr;
	QPushButton *m_export_retry_btn = nullptr;
	QPushButton *m_copy_export_btn = nullptr;
};

} // namespace playtape::frontend
