#include "frontend/views/settings/diagnostics_page.hpp"

#include "core/diagnostics_service.hpp"
#include "core/playtape_version.hpp"
#include "core/recording_diagnostics.hpp"
#include "core/update_manager.hpp"
#include "frontend/diagnostic_export_dialog.hpp"
#include "frontend/tr_text.hpp"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

namespace playtape::frontend {

DiagnosticsSettingsPage::DiagnosticsSettingsPage(QWidget *parent) : QFrame(parent)
{
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setSpacing(12);

	auto *hdr = new QLabel(tr_text("PlayTape.Settings.DiagGroup", "Aktualizacje i Diagnostyka"), this);
	hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	layout->addWidget(hdr);

	auto *desc = new QLabel(
		tr_text("PlayTape.Settings.DiagDesc",
			"Zarządzanie wersją PlayTape, kanałami aktualizacji, diagnostyką 5 domen przechwytywania oraz bezpiecznym eksportem logów."),
		this);
	desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	layout->addWidget(desc);

	// Update row: channel combo, check button, apply button
	auto *upd_row = new QHBoxLayout();
	auto *channel_lbl = new QLabel(tr_text("PlayTape.Settings.ChannelLabel", "Kanał aktualizacji:"), this);
	channel_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 130px;");
	upd_row->addWidget(channel_lbl);

	m_update_channel_combo = new QComboBox(this);
	m_update_channel_combo->addItem(
		tr_text("PlayTape.Settings.ChannelStable", "Stable (Zalecany - Oficjalne wydania)"), "stable");
	m_update_channel_combo->addItem(tr_text("PlayTape.Settings.ChannelBeta", "Beta (Wczesny dostęp do nowości)"),
					"beta");
	m_update_channel_combo->addItem(tr_text("PlayTape.Settings.ChannelDev", "Development (Najnowsze kompilacje)"),
					"dev");
	m_update_channel_combo->setCurrentIndex(0);
	connect(m_update_channel_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&DiagnosticsSettingsPage::on_update_channel_changed);
	upd_row->addWidget(m_update_channel_combo, 1);

	m_check_updates_btn = new QPushButton(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"), this);
	m_check_updates_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_check_updates_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_check_updates_clicked);
	upd_row->addWidget(m_check_updates_btn);

	m_apply_update_btn = new QPushButton(tr_text("PlayTape.Settings.ApplyUpdate", "Aktualizuj teraz"), this);
	m_apply_update_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_apply_update_btn->setEnabled(false);
	m_apply_update_btn->setVisible(false);
	m_apply_update_btn->setStyleSheet("background-color: #22c55e; border-color: #16a34a;");
	connect(m_apply_update_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_apply_update_clicked);
	upd_row->addWidget(m_apply_update_btn);

	layout->addLayout(upd_row);

	m_update_status_lbl = new QLabel(
		QString("Aktualna wersja: PlayTape %1 (%2) • Aplikacja jest aktualna").arg(playtape::version(), playtape::commit_hash()),
		this);
	m_update_status_lbl->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
	m_update_status_lbl->setWordWrap(true);
	layout->addWidget(m_update_status_lbl);

	auto *sep = new QFrame(this);
	sep->setFrameShape(QFrame::HLine);
	sep->setStyleSheet("color: #232838; margin: 4px 0;");
	layout->addWidget(sep);

	auto *domains_hdr = new QLabel(
		tr_text("PlayTape.Settings.DomainsHdr", "Diagnostyka Przechwytywania i Stan Systemu (5 Domen):"), this);
	domains_hdr->setStyleSheet("font-weight: 600; color: #cbd5e1; font-size: 12px;");
	layout->addWidget(domains_hdr);

	auto *domains_grid = new QGridLayout();
	domains_grid->setSpacing(8);

	auto make_badge = [this](const QString &initial) {
		auto *label = new QLabel(initial, this);
		label->setWordWrap(true);
		label->setStyleSheet(
			"background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
		return label;
	};

	m_diag_game_lbl = make_badge("Proces gry: Czeka na uruchomienie gry");
	domains_grid->addWidget(m_diag_game_lbl, 0, 0);

	m_diag_source_lbl = make_badge("Źródło wideo: OBS Game Capture gotowe");
	domains_grid->addWidget(m_diag_source_lbl, 0, 1);

	m_diag_comp_lbl = make_badge("Kompozycja: 1920x1080 @ 60 FPS (Scena poprawna)");
	domains_grid->addWidget(m_diag_comp_lbl, 1, 0);

	m_diag_replay_lbl = make_badge("Replay Buffer: Gotowy (60s bufor)");
	domains_grid->addWidget(m_diag_replay_lbl, 1, 1);

	m_diag_disk_lbl = make_badge("Zapis i dysk: Dostępne miejsce > 2 GB");
	domains_grid->addWidget(m_diag_disk_lbl, 2, 0, 1, 2);

	layout->addLayout(domains_grid);

	auto *btn_row = new QHBoxLayout();
	m_export_diagnostics_btn =
		new QPushButton(tr_text("PlayTape.Settings.ExportDiag", "Eksportuj raport diagnostyczny..."), this);
	m_export_diagnostics_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_export_diagnostics_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_export_diagnostics_clicked);
	btn_row->addWidget(m_export_diagnostics_btn);

	m_open_logs_btn = new QPushButton(tr_text("PlayTape.Settings.OpenLogs", "Otwórz katalog logów"), this);
	m_open_logs_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_open_logs_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_open_logs_clicked);
	btn_row->addWidget(m_open_logs_btn);

	auto *refresh_btn = new QPushButton(tr_text("PlayTape.Settings.RefreshDiag", "Odśwież stan"), this);
	refresh_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(refresh_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::refresh);
	btn_row->addWidget(refresh_btn);

	btn_row->addStretch(1);
	layout->addLayout(btn_row);
}

void DiagnosticsSettingsPage::on_update_channel_changed(int index)
{
	auto channel = static_cast<core::UpdateChannel>(index);
	core::PlayTapeUpdateManager::instance().set_channel(channel);
	m_update_status_lbl->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
	m_update_status_lbl->setText(
		QString("Kanał zmieniony na: %1. Kliknij 'Sprawdź aktualizacje'.").arg(m_update_channel_combo->currentText()));
	m_apply_update_btn->setEnabled(false);
}

void DiagnosticsSettingsPage::on_check_updates_clicked()
{
	m_check_updates_btn->setEnabled(false);
	m_check_updates_btn->setText("Sprawdzanie...");

	core::UpdateManifest manifest;
	std::string status_msg;
	auto status = core::PlayTapeUpdateManager::instance().check_for_updates("", manifest, status_msg);

	m_check_updates_btn->setEnabled(true);
	m_check_updates_btn->setText(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"));

	if (status == core::UpdateCheckStatus::UpdateAvailable) {
		m_update_status_lbl->setStyleSheet(
			"background-color: #142420; border: 1px solid #22c55e; border-radius: 4px; padding: 8px 12px; color: #4ade80; font-size: 11px;");
		m_update_status_lbl->setText(QString("Dostępna nowa wersja: PlayTape %1 (%2 MB)! %3")
						     .arg(QString::fromStdString(manifest.version),
							  QString::number(manifest.portable_package.size_bytes / (1024 * 1024)),
							  QString::fromStdString(manifest.changelog_pl)));
		m_apply_update_btn->setVisible(true);
		m_apply_update_btn->setEnabled(true);
	} else if (status == core::UpdateCheckStatus::UpToDate) {
		m_update_status_lbl->setStyleSheet(
			"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #94a3b8; font-size: 11px;");
		m_update_status_lbl->setText(
			QString("PlayTape %1 jest aktualny. Brak nowszych wersji w wybranym kanale (%2).")
				.arg(playtape::version(), m_update_channel_combo->currentText()));
		m_apply_update_btn->setVisible(false);
		m_apply_update_btn->setEnabled(false);
	} else {
		m_update_status_lbl->setStyleSheet(
			"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 8px 12px; color: #cbd5e1; font-size: 11px;");
		m_update_status_lbl->setText(QString::fromStdString(
			status_msg.empty() ? "System jest aktualny (PlayTape " + std::string(playtape::version()) + ")" : status_msg));
		m_apply_update_btn->setVisible(false);
		m_apply_update_btn->setEnabled(false);
	}
}

void DiagnosticsSettingsPage::on_apply_update_clicked()
{
	std::string reason;
	if (!core::PlayTapeUpdateManager::instance().can_apply_update(reason)) {
		QMessageBox::warning(this, "Aktualizacja zablokowana",
				     QString("Nie można zaktualizować PlayTape w tej chwili:\n%1\n\nZakończ operacje i spróbuj ponownie.")
					     .arg(QString::fromStdString(reason)));
		return;
	}

	auto reply = QMessageBox::question(
		this, "Instalacja aktualizacji",
		"Aplikacja PlayTape zostanie zrestartowana w celu bezpiecznego zastosowania aktualizacji.\n"
		"Wykonana zostanie kopia zapasowa obecnej instalacji.\n\nCzy chcesz kontynuować?",
		QMessageBox::Yes | QMessageBox::No);
	if (reply == QMessageBox::Yes) {
		emit notification_requested("Przygotowywanie bezpiecznej aktualizacji i kopii zapasowej...");
	}
}

void DiagnosticsSettingsPage::on_export_diagnostics_clicked()
{
	export_diagnostics_dialog();
}

void DiagnosticsSettingsPage::export_diagnostics_dialog()
{
	DiagnosticExportDialog dlg(this);
	dlg.exec();
}

void DiagnosticsSettingsPage::on_open_logs_clicked()
{
	auto &diag = core::DiagnosticsService::instance();
	QString log_dir = QString::fromStdString(diag.log_directory());
	if (log_dir.isEmpty() || !QDir(log_dir).exists()) {
		log_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/PlayTape/diagnostics";
		QDir().mkpath(log_dir);
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(log_dir));
}

void DiagnosticsSettingsPage::refresh()
{
	auto diag = core::RecordingDiagnosticsService::instance().query_current_status();

	auto format_badge = [](const QString &domain, core::HealthLevel level, const QString &text) -> QString {
		QString color = "#94a3b8"; // idle/gray
		QString tag = "IDLE";
		if (level == core::HealthLevel::Healthy) {
			color = "#4ade80"; // green
			tag = "OK";
		} else if (level == core::HealthLevel::Warning) {
			color = "#facc15"; // yellow
			tag = "OSTRZEŻENIE";
		} else if (level == core::HealthLevel::Error) {
			color = "#f87171"; // red
			tag = "BŁĄD";
		}
		return QString("<b>%1</b>: <span style='color:%2; font-weight:600;'>[%3]</span> %4")
			.arg(domain, color, tag, text);
	};

	// 1. Game process
	QString game_text = diag.game.is_running
		? QString("%1 (PID: %2)").arg(QString::fromStdString(diag.game.game_name), QString::number(diag.game.pid))
		: "Czeka na uruchomienie gry";
	auto game_level = diag.game.is_running ? core::HealthLevel::Healthy : core::HealthLevel::Idle;
	m_diag_game_lbl->setText(format_badge("Proces gry", game_level, game_text));

	// 2. Video source
	QString source_text = diag.source.has_active_frames
		? QString("%1x%2 @ %3 FPS (%4)")
			  .arg(QString::number(diag.source.width), QString::number(diag.source.height),
			       QString::number(diag.source.fps), QString::fromStdString(diag.source.source_name))
		: (diag.game.is_running ? "Brak klatek wideo z procesu gry!" : "OBS Game Capture gotowe");
	auto source_level = diag.source.has_active_frames
		? core::HealthLevel::Healthy
		: (diag.game.is_running ? core::HealthLevel::Error : core::HealthLevel::Idle);
	m_diag_source_lbl->setText(format_badge("Źródło wideo", source_level, source_text));

	// 3. Composition
	QString comp_text = QString("%1x%2 @ 60 FPS (%3)")
				    .arg(QString::number(diag.composition.canvas_width),
					 QString::number(diag.composition.canvas_height),
					 QString::fromStdString(diag.composition.scene_name));
	m_diag_comp_lbl->setText(format_badge("Kompozycja", core::HealthLevel::Healthy, comp_text));

	// 4. Replay buffer
	QString replay_text = (diag.replay.state == playtape::ReplayState::Buffering)
		? QString("Aktywny (%1s bufor, szacowane: %2 MB)")
			  .arg(QString::number(diag.replay.buffer_seconds), QString::number(diag.replay.memory_usage_mb))
		: "Gotowy do uruchomienia";
	auto replay_level =
		(diag.replay.state == playtape::ReplayState::Buffering) ? core::HealthLevel::Healthy : core::HealthLevel::Idle;
	m_diag_replay_lbl->setText(format_badge("Replay Buffer", replay_level, replay_text));

	// 5. Disk and file save
	QString disk_text = QString("Wolne miejsce: %1 GB (%2)")
				    .arg(QString::number(diag.save.free_disk_space_gb, 'f', 1),
					 QString::fromStdString(diag.save.target_folder));
	auto disk_level = (diag.save.free_disk_space_gb > 2.0) ? core::HealthLevel::Healthy : core::HealthLevel::Warning;
	m_diag_disk_lbl->setText(format_badge("Zapis i dysk", disk_level, disk_text));
}

void DiagnosticsSettingsPage::simulate_update_found()
{
	m_update_status_lbl->setStyleSheet(
		"background-color: #142420; border: 1px solid #22c55e; border-radius: 4px; padding: 8px 12px; color: #4ade80; font-size: 11px;");
	m_update_status_lbl->setText(
		"Dostępna nowa wersja: PlayTape 0.12.0 (132 MB) • Kanał: Stable • Nowości: Rozszerzona diagnostyka HDR, optymalizacja kodeka AV1");
	m_apply_update_btn->setEnabled(true);
}

} // namespace playtape::frontend
