#include "frontend/views/settings/diagnostics_page.hpp"

#include "core/app_paths.hpp"
#include "core/diagnostics_service.hpp"
#include "core/path_utils.hpp"
#include "core/playtape_version.hpp"
#include "core/recording_diagnostics.hpp"
#include "core/config.hpp"
#include "core/release_check.hpp"
#include "frontend/diagnostic_export_dialog.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/settings/settings_widgets.hpp"
#include "playtape/logic/version_compare.hpp"

#include <QCheckBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

using core::HealthLevel;

QString level_word(HealthLevel level)
{
	if (level == HealthLevel::Healthy) return QStringLiteral("OK");
	if (level == HealthLevel::Warning) return tr_text("PlayTape.Diag.TagWarning", "OSTRZEŻENIE");
	if (level == HealthLevel::Error) return tr_text("PlayTape.Diag.TagError", "BŁĄD");
	return QStringLiteral("IDLE");
}

const char *level_pill_class(HealthLevel level)
{
	if (level == HealthLevel::Healthy) return "ptPill ptPillOk";
	if (level == HealthLevel::Warning) return "ptPill ptPillWarn";
	if (level == HealthLevel::Error) return "ptPill ptPillErr";
	return "ptPill";
}

DiagBadge game_badge(const core::GameProcessDiagnostics &game)
{
	if (!game.is_running) {
		return {HealthLevel::Idle, tr_text("PlayTape.Diag.GameWaiting", "Czeka na uruchomienie gry")};
	}
	return {HealthLevel::Healthy,
		QString("%1 (PID: %2)").arg(QString::fromStdString(game.game_name), QString::number(game.pid))};
}

DiagBadge source_badge(const core::UnifiedRecordingDiagnostics &diag)
{
	const auto &source = diag.source;
	if (source.has_active_frames) {
		return {HealthLevel::Healthy,
			QString("%1x%2 @ %3 FPS (%4)")
				.arg(QString::number(source.width), QString::number(source.height),
				     QString::number(source.fps), QString::fromStdString(source.source_name))};
	}
	if (diag.game.is_running) {
		return {HealthLevel::Error, tr_text("PlayTape.Diag.SourceNoFrames", "Brak klatek wideo z procesu gry!")};
	}
	return {HealthLevel::Idle, tr_text("PlayTape.Diag.SourceReady", "Przechwytywanie gry gotowe")};
}

DiagBadge composition_badge(const core::CompositionDiagnostics &composition)
{
	return {HealthLevel::Healthy,
		QString("%1x%2 @ %3 FPS (%4)")
			.arg(QString::number(composition.canvas_width), QString::number(composition.canvas_height),
			     QString::number(composition.fps), QString::fromStdString(composition.scene_name))};
}

DiagBadge replay_badge(const core::ReplayDiagnostics &replay)
{
	if (replay.state != playtape::ReplayState::Buffering) {
		return {HealthLevel::Idle, tr_text("PlayTape.Diag.ReplayReady", "Gotowy do uruchomienia")};
	}
	return {HealthLevel::Healthy,
		tr_text("PlayTape.Diag.ReplayActive", "Aktywny (%1 s, limit pamięci %2 MB)")
			.arg(QString::number(replay.buffer_seconds), QString::number(replay.memory_limit_mb))};
}

DiagBadge disk_badge(const core::FileSaveDiagnostics &save)
{
	return {save.free_disk_space_gb > 2.0 ? HealthLevel::Healthy : HealthLevel::Warning,
		tr_text("PlayTape.Diag.DiskFree", "Wolne miejsce: %1 GB (%2)")
			.arg(QString::number(save.free_disk_space_gb, 'f', 1), QString::fromStdString(save.target_folder))};
}

QFrame *make_diag_card(QWidget *parent, const QString &heading, QVBoxLayout **layout_out)
{
	auto *card = new QFrame(parent);
	card->setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(card);
	layout->setContentsMargins(16, 14, 16, 14);
	layout->setSpacing(10);
	auto *title = new QLabel(heading, card);
	title->setProperty("class", "ptHeaderCaps");
	layout->addWidget(title);
	*layout_out = layout;
	return card;
}

QLabel *make_diag_caption(QWidget *parent, const QString &text)
{
	auto *label = new QLabel(text, parent);
	label->setProperty("class", "ptDiagCaption");
	label->setFixedWidth(132);
	label->setWordWrap(true);
	label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	return label;
}

QLabel *add_session_row(QVBoxLayout *layout, QWidget *parent, const QString &caption)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);
	row->addWidget(make_diag_caption(parent, caption));
	auto *value = new QLabel(parent);
	value->setProperty("class", "ptDiagValue");
	value->setWordWrap(true);
	row->addWidget(value, 1);
	layout->addLayout(row);
	return value;
}

QLabel *add_domain_row(QVBoxLayout *layout, QWidget *parent, const QString &caption, const char *pill_name)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);
	row->addWidget(make_diag_caption(parent, caption));
	auto *value = new QLabel(parent);
	value->setProperty("class", "ptDiagValue");
	value->setWordWrap(true);
	row->addWidget(value, 1);
	auto *pill = new QLabel(parent);
	pill->setObjectName(pill_name);
	pill->setProperty("class", "ptPill");
	row->addWidget(pill);
	layout->addLayout(row);
	return value;
}

} // namespace

QFrame *DiagnosticsSettingsPage::build_updates_card(QWidget *parent)
{
	auto *updates_card = new QFrame(parent);
	updates_card->setProperty("class", "PlayTapeCard");
	auto *updates_layout = new QVBoxLayout(updates_card);
	updates_layout->setContentsMargins(16, 14, 16, 14);
	updates_layout->setSpacing(10);

	auto *hdr = new QLabel(tr_text("PlayTape.Settings.DiagGroup", "Aktualizacje i Diagnostyka"), updates_card);
	hdr->setProperty("class", "ptCardTitle");
	updates_layout->addWidget(hdr);

	auto *desc = new QLabel(
		tr_text("PlayTape.Settings.DiagDesc",
			"Wersja PlayTape i sprawdzanie aktualizacji (tylko powiadomienie), diagnostyka przechwytywania w 5 obszarach i bezpieczny eksport logów."),
		updates_card);
	desc->setProperty("class", "ptInfoText");
	desc->setWordWrap(true);
	updates_layout->addWidget(desc);

	// The check box takes a row of its own: with the buttons beside it the card is wider than a compact window.
	m_update_on_start_check = new ToggleCheck(
		tr_text("PlayTape.Update.OnStart", "Sprawdzaj przy starcie (raz dziennie, tylko powiadomienie)"), updates_card);
	m_update_on_start_check->setChecked(Config::instance().data().update_check_on_start);
	connect(m_update_on_start_check, &QCheckBox::toggled, this,
		[](bool on) { Config::instance().update([&](ConfigData &d) { d.update_check_on_start = on; }); });
	updates_layout->addWidget(m_update_on_start_check);
	auto *upd_row = new QHBoxLayout();

	m_check_updates_btn = new QPushButton(tr_text("PlayTape.Settings.CheckUpdates", "Sprawdź aktualizacje"), updates_card);
	m_check_updates_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_check_updates_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_check_updates_clicked);
	upd_row->addWidget(m_check_updates_btn);

	// REL-04: no in-app installation; the button only opens the release page in the browser.
	m_apply_update_btn = new QPushButton(tr_text("PlayTape.Update.OpenRelease", "Otwórz stronę wydania"), updates_card);
	m_apply_update_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_apply_update_btn->setVisible(false);
	connect(m_apply_update_btn, &QPushButton::clicked, this, [this]() {
		if (!m_release_url.isEmpty()) QDesktopServices::openUrl(QUrl(m_release_url));
	});
	connect(&core::ReleaseChecker::instance(), &core::ReleaseChecker::finished, this,
		&DiagnosticsSettingsPage::show_release_check_result);
	upd_row->addWidget(m_apply_update_btn);
	upd_row->addStretch(1);
	updates_layout->addLayout(upd_row);

	m_update_status_lbl = new QLabel(
		tr_text("PlayTape.Update.NotChecked", "Wersja PlayTape %1 (%2) • nie sprawdzano aktualizacji")
			.arg(playtape::version(), playtape::commit_hash()),
		updates_card);
	m_update_status_lbl->setProperty("class", "ptDiagBox");
	m_update_status_lbl->setWordWrap(true);
	updates_layout->addWidget(m_update_status_lbl);
	return updates_card;
}

DiagnosticsSettingsPage::DiagnosticsSettingsPage(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeDiagnosticsPage");
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(12);

	layout->addWidget(build_updates_card(this));

	// AP-06c: session/encoder card next to the five-domain status card (mock AP7b).
	auto *middle = new TwoColumns(this);
	QVBoxLayout *session_layout = nullptr;
	auto *session_card = make_diag_card(this, tr_text("PlayTape.Diag.SessionCard", "Sesja i enkoder"), &session_layout);
	m_diag_version_lbl = add_session_row(session_layout, session_card, tr_text("PlayTape.Diag.VersionRow", "Wersja PlayTape"));
	m_diag_encoder_lbl = add_session_row(session_layout, session_card, tr_text("PlayTape.Diag.EncoderRow", "Enkoder (wykryty)"));
	auto *canvas_lbl = add_session_row(session_layout, session_card, tr_text("PlayTape.Diag.CanvasRow", "Kanwa przechwytywania"));
	auto *buffer_lbl = add_session_row(session_layout, session_card, tr_text("PlayTape.Diag.BufferRow", "Bufor powtórek"));
	auto *folder_lbl = add_session_row(session_layout, session_card, tr_text("PlayTape.Diag.FolderRow", "Folder nagrań"));
	session_layout->addStretch(1);
	middle->add_left(session_card);

	QVBoxLayout *domains_layout = nullptr;
	auto *domains_card = make_diag_card(this, tr_text("PlayTape.Diag.DomainsCard", "Stan domen"), &domains_layout);
	m_diag_game_lbl = add_domain_row(domains_layout, domains_card, tr_text("PlayTape.Diag.Game", "Proces gry"), "PlayTapeDiagGamePill");
	m_diag_source_lbl = add_domain_row(domains_layout, domains_card, tr_text("PlayTape.Diag.Source", "Źródło wideo"), "PlayTapeDiagSourcePill");
	m_diag_comp_lbl = add_domain_row(domains_layout, domains_card, tr_text("PlayTape.Diag.Composition", "Kompozycja"), "PlayTapeDiagCompPill");
	m_diag_replay_lbl = add_domain_row(domains_layout, domains_card, tr_text("PlayTape.Diag.Replay", "Bufor powtórek"), "PlayTapeDiagReplayPill");
	m_diag_disk_lbl = add_domain_row(domains_layout, domains_card, tr_text("PlayTape.Diag.Disk", "Zapis i dysk"), "PlayTapeDiagDiskPill");
	m_diag_summary_lbl = new QLabel(domains_card);
	m_diag_summary_lbl->setObjectName("PlayTapeDiagSummary");
	m_diag_summary_lbl->setProperty("class", "ptPill");
	domains_layout->addWidget(m_diag_summary_lbl, 0, Qt::AlignLeft);
	domains_layout->addStretch(1);
	middle->add_right(domains_card);
	layout->addWidget(middle);

	QVBoxLayout *export_layout = nullptr;
	auto *export_card = make_diag_card(this, tr_text("PlayTape.Diag.ExportCard", "Eksport raportu diagnostycznego"), &export_layout);
	auto *export_desc = new QLabel(
		tr_text("PlayTape.Diag.ExportDesc",
			"Jeden raport z bieżącej sesji do zgłoszenia błędu: wersje, enkoder, kanwa, limit bufora i folder. Nic nie jest wysyłane automatycznie."),
		export_card);
	export_desc->setProperty("class", "ptInfoText");
	export_desc->setWordWrap(true);
	export_layout->addWidget(export_desc);

	auto *btn_row = new QGridLayout(); // two columns: four buttons in one row are wider than a compact window
	btn_row->setHorizontalSpacing(8);
	btn_row->setVerticalSpacing(8);
	btn_row->setColumnStretch(2, 1);
	m_export_diagnostics_btn =
		new QPushButton(tr_text("PlayTape.Settings.ExportDiag", "Eksportuj raport diagnostyczny..."), export_card);
	m_export_diagnostics_btn->setProperty("class", "PlayTapePrimaryBtn");
	connect(m_export_diagnostics_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_export_diagnostics_clicked);
	btn_row->addWidget(m_export_diagnostics_btn, 0, 0);

	m_copy_summary_btn = new QPushButton(tr_text("PlayTape.Diag.CopySummary", "Kopiuj podsumowanie"), export_card);
	m_copy_summary_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_copy_summary_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_copy_summary_clicked);
	btn_row->addWidget(m_copy_summary_btn, 0, 1);

	m_open_logs_btn = new QPushButton(tr_text("PlayTape.Settings.OpenLogs", "Otwórz katalog logów"), export_card);
	m_open_logs_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_open_logs_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::on_open_logs_clicked);
	btn_row->addWidget(m_open_logs_btn, 1, 0);

	auto *refresh_btn = new QPushButton(tr_text("PlayTape.Settings.RefreshDiag", "Odśwież stan"), export_card);
	refresh_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(refresh_btn, &QPushButton::clicked, this, &DiagnosticsSettingsPage::refresh);
	btn_row->addWidget(refresh_btn, 1, 1);

	export_layout->addLayout(btn_row);
	layout->addWidget(export_card);

	// Wiersze sesji kanwy/bufora/folderu nie mają osobnych memberów: refresh() je znajduje po nazwach.
	canvas_lbl->setObjectName("PlayTapeDiagCanvasValue");
	buffer_lbl->setObjectName("PlayTapeDiagBufferValue");
	folder_lbl->setObjectName("PlayTapeDiagFolderValue");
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
		log_dir = QString::fromStdString(core::to_utf8(core::app_data_dir() / "diagnostics"));
		QDir().mkpath(log_dir);
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(log_dir));
}

void DiagnosticsSettingsPage::showEvent(QShowEvent *event)
{
	QFrame::showEvent(event);
	refresh();
}

void DiagnosticsSettingsPage::apply_badges(const std::array<DiagBadge, 5> &badges)
{
	QLabel *values[] = {m_diag_game_lbl, m_diag_source_lbl, m_diag_comp_lbl, m_diag_replay_lbl, m_diag_disk_lbl};
	const char *pill_names[] = {"PlayTapeDiagGamePill", "PlayTapeDiagSourcePill", "PlayTapeDiagCompPill",
				   "PlayTapeDiagReplayPill", "PlayTapeDiagDiskPill"};
	int errors = 0;
	int warnings = 0;
	for (int i = 0; i < 5; ++i) {
		if (values[i]) values[i]->setText(badges[i].text);
		if (auto *pill = findChild<QLabel *>(pill_names[i])) {
			pill->setText(level_word(badges[i].level));
			set_pt_class(pill, level_pill_class(badges[i].level));
		}
		errors += badges[i].level == HealthLevel::Error ? 1 : 0;
		warnings += badges[i].level == HealthLevel::Warning ? 1 : 0;
	}
	if (!m_diag_summary_lbl) return;
	if (errors > 0) {
		m_diag_summary_lbl->setText(tr_text("PlayTape.Diag.SummaryErr", "Błędy: %1").arg(errors));
		set_pt_class(m_diag_summary_lbl, "ptPill ptPillErr");
	} else if (warnings > 0) {
		m_diag_summary_lbl->setText(tr_text("PlayTape.Diag.SummaryWarn", "Ostrzeżenia: %1").arg(warnings));
		set_pt_class(m_diag_summary_lbl, "ptPill ptPillWarn");
	} else {
		m_diag_summary_lbl->setText(tr_text("PlayTape.Diag.SummaryOk", "Systemy krytyczne: OK"));
		set_pt_class(m_diag_summary_lbl, "ptPill ptPillOk");
	}
}

QStringList DiagnosticsSettingsPage::fill_session_rows(const core::UnifiedRecordingDiagnostics &diag,
						       const std::array<DiagBadge, 5> &badges)
{
	const QString version_text = QString("%1 (%2)").arg(playtape::version(), playtape::commit_hash());
	const QString encoder_text = recording_encoder_label();
	const QString canvas_text = QString("%1×%2 @ %3 FPS")
				    .arg(QString::number(diag.composition.canvas_width),
					 QString::number(diag.composition.canvas_height), QString::number(diag.composition.fps));
	if (m_diag_version_lbl) m_diag_version_lbl->setText(version_text);
	if (m_diag_encoder_lbl) m_diag_encoder_lbl->setText(encoder_text);
	if (auto *canvas = findChild<QLabel *>("PlayTapeDiagCanvasValue")) canvas->setText(canvas_text);
	if (auto *buffer = findChild<QLabel *>("PlayTapeDiagBufferValue")) buffer->setText(badges[3].text);
	if (auto *folder = findChild<QLabel *>("PlayTapeDiagFolderValue")) folder->setText(badges[4].text);
	return {QStringLiteral("PlayTape %1").arg(version_text),
		tr_text("PlayTape.Diag.EncoderRow", "Enkoder (wykryty)") + ": " + encoder_text,
		tr_text("PlayTape.Diag.CanvasRow", "Kanwa przechwytywania") + ": " + canvas_text,
		tr_text("PlayTape.Diag.BufferRow", "Bufor powtórek") + ": " + badges[3].text,
		tr_text("PlayTape.Diag.FolderRow", "Folder nagrań") + ": " + badges[4].text};
}

void DiagnosticsSettingsPage::refresh()
{
	const auto diag = core::RecordingDiagnosticsService::instance().query_current_status();
	const std::array<DiagBadge, 5> badges = {game_badge(diag.game), source_badge(diag), composition_badge(diag.composition),
						 replay_badge(diag.replay), disk_badge(diag.save)};
	apply_badges(badges);
	QStringList lines = fill_session_rows(diag, badges);
	lines << tr_text("PlayTape.Diag.Game", "Proces gry") + ": [" + level_word(badges[0].level) + "] " + badges[0].text;
	lines << tr_text("PlayTape.Diag.Source", "Źródło wideo") + ": [" + level_word(badges[1].level) + "] " + badges[1].text;
	lines << tr_text("PlayTape.Diag.Composition", "Kompozycja") + ": [" + level_word(badges[2].level) + "] " + badges[2].text;
	lines << tr_text("PlayTape.Diag.Replay", "Bufor powtórek") + ": [" + level_word(badges[3].level) + "] " + badges[3].text;
	lines << tr_text("PlayTape.Diag.Disk", "Zapis i dysk") + ": [" + level_word(badges[4].level) + "] " + badges[4].text;
	m_summary_text = lines.join(QLatin1Char('\n'));
}

void DiagnosticsSettingsPage::on_copy_summary_clicked()
{
	if (!m_summary_text.isEmpty()) QGuiApplication::clipboard()->setText(m_summary_text);
}

void DiagnosticsSettingsPage::simulate_update_found()
{
	set_pt_class(m_update_status_lbl, "ptDiagBoxOk");
	m_update_status_lbl->setText(
		"Dostępna nowa wersja: PlayTape 0.12.0 (132 MB) • Kanał: Stable • Nowości: Rozszerzona diagnostyka HDR, optymalizacja kodeka AV1");
	m_apply_update_btn->setEnabled(true);
}

} // namespace playtape::frontend
