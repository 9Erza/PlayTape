#pragma once

// A-01a: "Smart Clips" settings page, extracted from PlayTapeWorkspace.

#include <QFrame>

class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

namespace playtape::frontend {

class SmartClipsSettingsPage : public QFrame {
	Q_OBJECT

public:
	explicit SmartClipsSettingsPage(QWidget *parent = nullptr);

	void refresh_state();
	void simulate_active_status();

signals:
	void status_changed(const QString &status, bool enabled);

private slots:
	void on_master_toggled(bool checked);
	void on_cs2_toggled(bool checked);
	void on_lol_toggled(bool checked);
	void on_dota2_toggled(bool checked);
	void on_pre_roll_changed(int value);
	void on_post_roll_changed(int value);
	void on_cooldown_changed(int value);
	void on_max_session_changed(int value);
	void on_notifications_toggled(bool checked);
	void on_install_cs2_gsi_clicked();
	void on_install_dota2_gsi_clicked();

private:
	QCheckBox *m_master_check = nullptr;
	QCheckBox *m_cs2_check = nullptr;
	QCheckBox *m_lol_check = nullptr;
	QCheckBox *m_dota2_check = nullptr;
	QSlider *m_pre_slider = nullptr;
	QSpinBox *m_pre_spin = nullptr;
	QSlider *m_post_slider = nullptr;
	QSpinBox *m_post_spin = nullptr;
	QSlider *m_cooldown_slider = nullptr;
	QSpinBox *m_cooldown_spin = nullptr;
	QSpinBox *m_max_session_spin = nullptr;
	QCheckBox *m_notifications_check = nullptr;
	QLabel *m_status_lbl = nullptr;
	QPushButton *m_cs2_install_btn = nullptr;
	QPushButton *m_dota2_install_btn = nullptr;
};

} // namespace playtape::frontend
