#include "frontend/views/settings/diagnostics_page.hpp"

#include "core/diagnostics_service.hpp"
#include "core/playtape_version.hpp"
#include "core/recording_diagnostics.hpp"
#include "core/update_manager.hpp"
#include "core/config.hpp"
#include "core/release_check.hpp"
#include "frontend/diagnostic_export_dialog.hpp"
#include "frontend/tr_text.hpp"
#include "playtape/logic/version_compare.hpp"

#include <QCheckBox>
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
			"Wersja PlayTape i sprawdzanie aktualizacji (tylko powiadomienie), diagnostyka przechwytywania w 5 obszarach i bezpieczny eksport logów."),
		this);
	desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	layout->addWidget(desc);

	// Update row: channel combo, check button, apply button
	auto *upd_row = new QHBoxLayout();
	auto *channel_lbl = new QLabel(tr_text("PlayTape.Settings.ChannelLabel", "Kanał aktualizacji:"), this);
	channel_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 130px;");
	upd_row->addWidget(channel_lbl);
	channel_lbl->setVisible(false); // REL-04: one channel (GitHub Releases), no channel picker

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
	m_update_channel_combo->setVisible(false);
	m_update_on_start_check = new QCheckBox(
		tr_text("PlayTape.Update.OnStart", "Sprawdzaj przy starcie (raz dziennie, tylko powiadomienie)"), this);
	m_update_on_start_check->setChecked(Config::instance().data().update_check_on_start);
	connect(m_update_on_start_check, &QCheckBox::toggled, this,
		[](bool on) { Config::instance().update([&](ConfigData &d) { d.update_check_on_start = on; }); });
	upd_row->addWidget(m_update_on_start_check, 1);

	m_check_updates_btn = new QPushButton(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"), this);
	m_check_updates_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_check_updates_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_check_updates_clicked);
	upd_row->addWidget(m_check_updates_btn);

	// REL-04: no in-app installation; the button only opens the release page in the browser.
	m_apply_update_btn = new QPushButton(tr_text("PlayTape.Update.OpenRelease", "Otwórz stronę wydania"), this);
	m_apply_update_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_apply_update_btn->setVisible(false);
	connect(m_apply_update_btn, &QPushButton::clicked, this, [this]() {
		if (!m_release_url.isEmpty()) QDesktopServices::openUrl(QUrl(m_release_url));
	});
	connect(&core::ReleaseChecker::instance(), &core::ReleaseChecker::finished, this,
		&DiagnosticsSettingsPage::show_release_check_result);
	upd_row->addWidget(m_apply_update_btn);

	layout->addLayout(upd_row);

	m_update_status_lbl = new QLabel(
		tr_text("PlayTape.Update.NotChecked", "Wersja PlayTape %1 (%2) • nie sprawdzano aktualizacji")
			.arg(playtape::version(), playtape::commit_hash()),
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

	m_diag_source_lbl = make_badge(tr_text("PlayTape.Diag.SourceInit", "Źródło wideo: OBS Game Capture gotowe"));
	domains_grid->addWidget(m_diag_source_lbl, 0, 1);

	m_diag_comp_lbl = make_badge("Kompozycja: 1920x1080 @ 60 FPS (Scena poprawna)");
	domains_grid->addWidget(m_diag_comp_lbl, 1, 0);

	m_diag_replay_lbl = make_badge("Replay Buffer: Gotowy (60s bufor)");
	domains_grid->addWidget(m_diag_replay_lbl, 1, 1);

	m_diag_disk_lbl = make_badge(tr_text("PlayTape.Diag.DiskInit", "Zapis i dysk: Dostępne miejsce > 2 GB"));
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
		QString(tr_text("PlayTape.Diag.ChannelChanged", "Kanał zmieniony na: %1. Kliknij 'Sprawdź aktualizacje'.")).arg(m_update_channel_combo->currentText()));
	m_apply_update_btn->setEnabled(false);
}

void DiagnosticsSettingsPage::show_release_check_result(int result, const QString &version, const QString &url,
							 const QString &message)
{
	m_check_updates_btn->setEnabled(true);
	m_check_updates_btn->setText(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"));
	m_release_url = url;
	const bool newer = result == static_cast<int>(core::ReleaseCheckResult::NewerAvailable);
	const bool prerelease = logic::is_prerelease_version(playtape::version());
	const bool show_prerelease_hint = !newer && prerelease &&
					  result == static_cast<int>(core::ReleaseCheckResult::UpToDate);
	m_apply_update_btn->setVisible(newer || show_prerelease_hint);
	m_apply_update_btn->setText(tr_text("PlayTape.Update.OpenRelease", "Otwórz stronę wydania"));
	if (newer) {
		m_update_status_lbl->setText(tr_text("PlayTape.Update.Newer", "Dostępna nowa wersja: %1 (masz %2).")
						     .arg(version, playtape::version()));
	} else if (show_prerelease_hint) {
		// REL-13: /releases/latest ignores pre-releases, so "up to date" would be a false claim
		// on an alpha build. Point the tester at the releases page instead.
		m_release_url = QString::fromUtf8(core::kReleasesPageUrl);
		m_apply_update_btn->setText(tr_text("PlayTape.Update.OpenReleases", "Otwórz stronę wydań"));
		m_update_status_lbl->setText(
			tr_text("PlayTape.Update.PrereleaseHint",
				"Wersja testowa %1. GitHub pokazuje tylko stabilne wydania - nowszą alfę sprawdź na stronie wydań.")
				.arg(playtape::version()));
	} else if (result == static_cast<int>(core::ReleaseCheckResult::UpToDate)) {
		m_update_status_lbl->setText(tr_text("PlayTape.Update.UpToDate", "Masz najnowszą wersję (%1).")
						     .arg(playtape::version()));
	} else if (message == "no-public-release") {
		m_update_status_lbl->setText(tr_text("PlayTape.Update.NoRelease",
						     "Brak publicznego wydania do porównania (repozytorium prywatne lub brak wydań)."));
	} else {
		m_update_status_lbl->setText(
			tr_text("PlayTape.Update.Failed", "Nie udało się sprawdzić aktualizacji: %1").arg(message));
	}
}

void DiagnosticsSettingsPage::on_check_updates_clicked()
{
	// REL-04: GitHub Releases, notification only (the old local-manifest installer is no longer reachable).
	m_check_updates_btn->setEnabled(false);
	m_check_updates_btn->setText(tr_text("PlayTape.Update.Checking", "Sprawdzanie..."));
	core::ReleaseChecker::instance().check_now();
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
			tag = tr_text("PlayTape.Diag.TagWarning", "OSTRZEŻENIE");
		} else if (level == core::HealthLevel::Error) {
			color = "#f87171"; // red
			tag = tr_text("PlayTape.Diag.TagError", "BŁĄD");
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
	m_diag_source_lbl->setText(format_badge(tr_text("PlayTape.Diag.Source", "Źródło wideo"), source_level, source_text));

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
