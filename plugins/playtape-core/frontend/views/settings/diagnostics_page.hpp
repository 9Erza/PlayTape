#pragma once

// A-01a: "Aktualizacje i diagnostyka" settings page, extracted from PlayTapeWorkspace.

#include <QFrame>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace playtape::frontend {

class DiagnosticsSettingsPage : public QFrame {
	Q_OBJECT

public:
	explicit DiagnosticsSettingsPage(QWidget *parent = nullptr);

	// Refreshes the 5-domain diagnostics cards (called from the workspace UI timer).
	void refresh();
	void simulate_update_found();
	void export_diagnostics_dialog();

signals:
	void notification_requested(const QString &text);

private slots:
	void on_update_channel_changed(int index);
	void on_check_updates_clicked();
	void on_apply_update_clicked();
	void on_export_diagnostics_clicked();
	void on_open_logs_clicked();

private:
	QComboBox *m_update_channel_combo = nullptr;
	QPushButton *m_check_updates_btn = nullptr;
	QPushButton *m_apply_update_btn = nullptr;
	QCheckBox *m_update_on_start_check = nullptr;
	QString m_release_url;
	void show_release_check_result(int result, const QString &version, const QString &url, const QString &message);
	QLabel *m_update_status_lbl = nullptr;
	QLabel *m_diag_game_lbl = nullptr;
	QLabel *m_diag_source_lbl = nullptr;
	QLabel *m_diag_comp_lbl = nullptr;
	QLabel *m_diag_replay_lbl = nullptr;
	QLabel *m_diag_disk_lbl = nullptr;
	QPushButton *m_export_diagnostics_btn = nullptr;
	QPushButton *m_open_logs_btn = nullptr;
};

} // namespace playtape::frontend
