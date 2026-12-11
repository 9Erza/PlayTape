#pragma once

// A-01a: "Nagrywanie" settings page + output folder card, extracted from PlayTapeWorkspace.

#include <QWidget>
#include <QPoint>
#include <QString>

struct config_data;

class QCheckBox;
class QFrame;
class QGridLayout;
class QHBoxLayout;
class QVBoxLayout;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;

namespace playtape::frontend {

class RecordingSettingsPage : public QWidget {
	Q_OBJECT

public:
	explicit RecordingSettingsPage(QWidget *parent = nullptr);

	void refresh_displays();
	// R-09: select the values OBS currently uses (resolution, FPS, rate control, buffer length).
	void load_from_obs();
	// UX-02/REL-10: create and validate the output folder without touching settings.
	static bool prepare_output_folder(const QString &dir, QString *error_message = nullptr);
	// REL-10: transactional output folder update. The previous folder/profile
	// stays active when creation, writing or the profile save fails.
	bool set_output_folder(const QString &dir, QString *error_message = nullptr);
	bool apply_quick_preset(int width, int height, uint32_t fps, int buffer_seconds, const QString &codec);

signals:
	void notification_requested(const QString &text);
	void replay_duration_changed(int seconds);
	void auto_replay_changed(bool enabled);

private slots:
	void on_display_changed(int index);
	void on_res_changed(int index);
	void on_fps_changed(int index);
	void on_codec_changed(int index);
	void on_rc_changed(int index);
	void on_cbr_changed(int value);
	void on_advanced_toggled(bool checked);
	void on_duration_changed(int value);
	void on_auto_replay_toggled(bool checked);
	void on_auto_save_toggled(bool checked);
	void on_name_clips_toggled(bool checked);
	void on_browse_folder_clicked();
	void on_reset_folder_clicked();
	void on_apply_clicked();
	void on_reset_clicked();
	void discard_draft();
	void update_summary();

protected:
	void showEvent(QShowEvent *event) override; // UX-07b: fresh library-size preview

private:
	struct Draft {
		QString display;
		QPoint resolution;
		unsigned fps;
		QString codec;
		int rate_control;
		int bitrate;
		bool custom_video;
		QPoint custom_resolution;
		int custom_fps;
		QString scale_filter;

		QPoint output_resolution() const { return custom_video ? custom_resolution : resolution; }
		unsigned output_fps() const { return custom_video ? static_cast<unsigned>(custom_fps) : fps; }
		bool operator==(const Draft &other) const;
	};

	// recording_page_build.cpp: widgets and layout
	QVBoxLayout *build_scaffold(QVBoxLayout *outer);
	QFrame *build_recording_card();
	void build_hardware_badges(QVBoxLayout *layout, QWidget *card);
	void build_buffer_row(QGridLayout *grid, QWidget *card);
	void build_video_rows(QGridLayout *grid, QWidget *card);
	void build_encoder_rows(QGridLayout *grid, QWidget *card);
	void build_automation_checks(QVBoxLayout *layout, QWidget *card);
	void build_advanced_section(QVBoxLayout *layout, QWidget *card);
	void build_action_bar(QVBoxLayout *outer);
	// recording_page_folder.cpp: output folder and library limit
	QFrame *build_folder_card();
	QHBoxLayout *build_folder_row(QWidget *card, const QString &current_path);
	void build_library_limit_row(QVBoxLayout *layout, QWidget *card);

	Draft read_draft() const;
	bool has_draft() const;
	void update_draft_status();
	void apply_draft(bool from_wizard);
	void refresh_encoder_badge(); // UX-28
	QPushButton *m_use_hardware_btn = nullptr;
	bool m_use_hardware_requested = false;
	void load_from_profile(config_data *profile);
	QWidget *m_form_host = nullptr;
	QPushButton *m_discard_btn = nullptr;
	QLabel *m_draft_state = nullptr;
	Draft m_applied{};
	config_data *m_baseline_profile = nullptr;
	QString m_baseline_profile_name;
	bool m_draft_ready = false;
	bool m_apply_pending = false;
	bool m_show_saved_message = false;
	bool m_advanced_obs_profile = false;
	QComboBox *m_display_combo = nullptr;
	QComboBox *m_res_combo = nullptr;
	QComboBox *m_fps_combo = nullptr;
	QComboBox *m_codec_combo = nullptr;
	QComboBox *m_rc_combo = nullptr;
	QLabel *m_cbr_lbl = nullptr;
	QSpinBox *m_cbr_spin = nullptr;
	QLabel *m_ram_calc_lbl = nullptr;
	QLabel *m_limit_preview = nullptr; // UX-07b
	void update_limit_preview(int gb);
	QLabel *m_hardware_gpu_label = nullptr;
	QLabel *m_hardware_encoder_label = nullptr;
	QCheckBox *m_advanced_toggle = nullptr;
	QWidget *m_advanced_container = nullptr;
	QSpinBox *m_adv_width_spin = nullptr;
	QSpinBox *m_adv_height_spin = nullptr;
	QSpinBox *m_adv_fps_spin = nullptr;
	QComboBox *m_adv_scale_combo = nullptr;
	QPushButton *m_apply_btn = nullptr;
	QLabel *m_status_msg = nullptr;

	QSlider *m_duration_slider = nullptr;
	QSpinBox *m_duration_spin = nullptr;
	QTimer *m_duration_apply_timer = nullptr;
	QCheckBox *m_auto_replay_check = nullptr;
	QCheckBox *m_auto_save_check = nullptr;

	QLabel *m_output_folder_label = nullptr;
	QLabel *m_folder_warning_badge = nullptr;
	bool m_updating = false;
};

} // namespace playtape::frontend
