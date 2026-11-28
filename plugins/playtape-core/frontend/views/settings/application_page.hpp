#pragma once

// A-01a: "Aplikacja i działanie w tle" + "Interfejs użytkownika" settings pages.

#include <QWidget>

class QCheckBox;
class QComboBox;
class QSlider;
class QSpinBox;

namespace playtape::frontend {

class ApplicationSettingsPage : public QWidget {
	Q_OBJECT

public:
	explicit ApplicationSettingsPage(QWidget *parent = nullptr);

signals:
	void notification_requested(const QString &text);
	void ui_mode_changed(int index);
	void studio_visible_changed(bool visible);
	void first_run_wizard_requested();

private slots:
	void on_ui_mode_changed(int index);
	void on_preview_startup_toggled(bool checked);
	void on_autostart_toggled(bool checked);
	void on_start_minimized_toggled(bool checked);
	void on_close_action_changed(int index);
	void on_notifications_toggled(bool checked);
	void on_notify_saved_toggled(bool checked);
	void on_notify_errors_toggled(bool checked);
	void on_sound_save_toggled(bool checked);
	void on_ingame_toast_toggled(bool checked);
	void on_sound_error_toggled(bool checked);
	void on_sound_volume_changed(int value);
	void on_test_sound_clicked();
	void on_studio_visible_toggled(bool checked);
	void on_about_clicked();

private:
	QComboBox *m_ui_mode_combo = nullptr;
	QCheckBox *m_preview_startup_check = nullptr;
	QCheckBox *m_autostart_checkbox = nullptr;
	QCheckBox *m_start_minimized_checkbox = nullptr;
	QComboBox *m_close_action_combo = nullptr;
	QCheckBox *m_notifications_enabled_checkbox = nullptr;
	QCheckBox *m_notify_saved_checkbox = nullptr;
	QCheckBox *m_notify_errors_checkbox = nullptr;
	QCheckBox *m_sound_save_checkbox = nullptr;
	QCheckBox *m_ingame_toast_checkbox = nullptr;
	QCheckBox *m_sound_error_checkbox = nullptr;
	QSlider *m_sound_volume_slider = nullptr;
	QSpinBox *m_sound_volume_spin = nullptr;
	QCheckBox *m_studio_visible_check = nullptr;
};

} // namespace playtape::frontend
