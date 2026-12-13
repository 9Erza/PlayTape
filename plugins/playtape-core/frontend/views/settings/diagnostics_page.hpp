#pragma once

// A-01a: "Aktualizacje i diagnostyka" settings page, extracted from PlayTapeWorkspace.

#include <QFrame>
#include <QStringList>
#include <array>

#include "core/recording_diagnostics.hpp"

class QCheckBox;
class QLabel;
class QPushButton;

namespace playtape::frontend {

// AP-06c: one diagnostics domain as (health level, plain text) — rendered as a row + status pill.
struct DiagBadge {
	core::HealthLevel level = core::HealthLevel::Idle;
	QString text;
};

class DiagnosticsSettingsPage : public QFrame {
	Q_OBJECT

public:
	explicit DiagnosticsSettingsPage(QWidget *parent = nullptr);

	// Refreshes the 5-domain diagnostics cards (on show and from the workspace UI timer).
	void refresh();
	void simulate_update_found();
	void export_diagnostics_dialog();

signals:
	void notification_requested(const QString &text);

protected:
	void showEvent(QShowEvent *event) override;

private slots:
	void on_check_updates_clicked();
	void on_export_diagnostics_clicked();
	void on_open_logs_clicked();
	void on_copy_summary_clicked();

private:
	QPushButton *m_check_updates_btn = nullptr;
	QPushButton *m_apply_update_btn = nullptr;
	QCheckBox *m_update_on_start_check = nullptr;
	QString m_release_url;
	void show_release_check_result(int result, const QString &version, const QString &url, const QString &message);
	QFrame *build_updates_card(QWidget *parent);
	void apply_badges(const std::array<DiagBadge, 5> &badges);
	QStringList fill_session_rows(const core::UnifiedRecordingDiagnostics &diag, const std::array<DiagBadge, 5> &badges);
	QLabel *m_update_status_lbl = nullptr;
	QLabel *m_diag_game_lbl = nullptr;
	QLabel *m_diag_source_lbl = nullptr;
	QLabel *m_diag_comp_lbl = nullptr;
	QLabel *m_diag_replay_lbl = nullptr;
	QLabel *m_diag_disk_lbl = nullptr;
	QPushButton *m_export_diagnostics_btn = nullptr;
	QPushButton *m_open_logs_btn = nullptr;
	QPushButton *m_copy_summary_btn = nullptr;
	QLabel *m_diag_summary_lbl = nullptr;
	QLabel *m_diag_version_lbl = nullptr;
	QLabel *m_diag_encoder_lbl = nullptr;
	QString m_summary_text;
};

} // namespace playtape::frontend
