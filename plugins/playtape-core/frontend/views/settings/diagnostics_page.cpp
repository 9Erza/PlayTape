#include "frontend/views/settings/diagnostics_page.hpp"

#include "core/diagnostics_service.hpp"
#include "core/playtape_version.hpp"
#include "core/recording_diagnostics.hpp"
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

namespace {

using core::HealthLevel;

QString badge(const QString &domain, HealthLevel level, const QString &text)
{
	QString color = "#94a3b8"; // idle/gray
	QString tag = "IDLE";
	if (level == HealthLevel::Healthy) {
		color = "#4ade80"; // green
		tag = "OK";
	} else if (level == HealthLevel::Warning) {
		color = "#facc15"; // yellow
		tag = tr_text("PlayTape.Diag.TagWarning", "OSTRZEŻENIE");
	} else if (level == HealthLevel::Error) {
		color = "#f87171"; // red
		tag = tr_text("PlayTape.Diag.TagError", "BŁĄD");
	}
	return QString("<b>%1</b>: <span style='color:%2; font-weight:600;'>[%3]</span> %4")
		.arg(domain, color, tag, text);
}

QString game_badge(const core::GameProcessDiagnostics &game)
{
	const QString domain = tr_text("PlayTape.Diag.Game", "Proces gry");
	if (!game.is_running) {
		return badge(domain, HealthLevel::Idle,
			     tr_text("PlayTape.Diag.GameWaiting", "Czeka na uruchomienie gry"));
	}
	return badge(domain, HealthLevel::Healthy,
		     QString("%1 (PID: %2)").arg(QString::fromStdString(game.game_name), QString::number(game.pid)));
}

QString source_badge(const core::UnifiedRecordingDiagnostics &diag)
{
	const QString domain = tr_text("PlayTape.Diag.Source", "Źródło wideo");
	const auto &source = diag.source;
	if (source.has_active_frames) {
		return badge(domain, HealthLevel::Healthy,
			     QString("%1x%2 @ %3 FPS (%4)")
				     .arg(QString::number(source.width), QString::number(source.height),
					  QString::number(source.fps), QString::fromStdString(source.source_name)));
	}
	if (diag.game.is_running) {
		return badge(domain, HealthLevel::Error,
			     tr_text("PlayTape.Diag.SourceNoFrames", "Brak klatek wideo z procesu gry!"));
	}
	return badge(domain, HealthLevel::Idle,
		     tr_text("PlayTape.Diag.SourceReady", "Przechwytywanie gry gotowe"));
}

QString composition_badge(const core::CompositionDiagnostics &composition)
{
	return badge(tr_text("PlayTape.Diag.Composition", "Kompozycja"), HealthLevel::Healthy,
		     QString("%1x%2 @ %3 FPS (%4)")
			     .arg(QString::number(composition.canvas_width), QString::number(composition.canvas_height),
				  QString::number(composition.fps), QString::fromStdString(composition.scene_name)));
}

QString replay_badge(const core::ReplayDiagnostics &replay)
{
	const QString domain = tr_text("PlayTape.Diag.Replay", "Bufor powtórek");
	if (replay.state != playtape::ReplayState::Buffering) {
		return badge(domain, HealthLevel::Idle,
			     tr_text("PlayTape.Diag.ReplayReady", "Gotowy do uruchomienia"));
	}
	return badge(domain, HealthLevel::Healthy,
		     tr_text("PlayTape.Diag.ReplayActive", "Aktywny (%1 s, limit pamięci %2 MB)")
			     .arg(QString::number(replay.buffer_seconds), QString::number(replay.memory_limit_mb)));
}

QString disk_badge(const core::FileSaveDiagnostics &save)
{
	return badge(tr_text("PlayTape.Diag.Disk", "Zapis i dysk"),
		     save.free_disk_space_gb > 2.0 ? HealthLevel::Healthy : HealthLevel::Warning,
		     tr_text("PlayTape.Diag.DiskFree", "Wolne miejsce: %1 GB (%2)")
			     .arg(QString::number(save.free_disk_space_gb, 'f', 1),
				  QString::fromStdString(save.target_folder)));
}

} // namespace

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

	// Update row: check on start, check now, open the release page
	auto *upd_row = new QHBoxLayout();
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

	// Filled by refresh(), which runs whenever the page is shown.
	auto make_badge = [this]() {
		auto *label = new QLabel(this);
		label->setWordWrap(true);
		label->setStyleSheet(
			"background-color: #161922; border-radius: 4px; padding: 6px 10px; color: #cbd5e1; font-size: 11px;");
		return label;
	};

	m_diag_game_lbl = make_badge();
	domains_grid->addWidget(m_diag_game_lbl, 0, 0);
	m_diag_source_lbl = make_badge();
	domains_grid->addWidget(m_diag_source_lbl, 0, 1);
	m_diag_comp_lbl = make_badge();
	domains_grid->addWidget(m_diag_comp_lbl, 1, 0);
	m_diag_replay_lbl = make_badge();
	domains_grid->addWidget(m_diag_replay_lbl, 1, 1);
	m_diag_disk_lbl = make_badge();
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

void DiagnosticsSettingsPage::showEvent(QShowEvent *event)
{
	QFrame::showEvent(event);
	refresh();
}

void DiagnosticsSettingsPage::refresh()
{
	const auto diag = core::RecordingDiagnosticsService::instance().query_current_status();
	m_diag_game_lbl->setText(game_badge(diag.game));
	m_diag_source_lbl->setText(source_badge(diag));
	m_diag_comp_lbl->setText(composition_badge(diag.composition));
	m_diag_replay_lbl->setText(replay_badge(diag.replay));
	m_diag_disk_lbl->setText(disk_badge(diag.save));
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
