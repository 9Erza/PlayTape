#include "frontend/views/settings/smart_clips_page.hpp"

#include "core/config.hpp"
#include "core/cs2_gsi_provider.hpp"
#include "core/dota2_gsi_provider.hpp"
#include "core/service_manager.hpp"
#include "core/smart_clip_manager.hpp"
#include "frontend/tr_text.hpp"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QAbstractButton>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QString experimental_warning()
{
	return tr_text("PlayTape.Smart.Warning",
		       "Funkcja eksperymentalna: nie została odpowiednio przetestowana ani zabezpieczona. "
		       "Nie wiadomo, jak zareagują na nią gry (także systemy anti-cheat). Używasz jej na własne ryzyko.");
}

} // namespace

SmartClipsSettingsPage::SmartClipsSettingsPage(QWidget *parent) : QFrame(parent)
{
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setSpacing(12);

	auto *hdr = new QLabel(tr_text("PlayTape.Smart.Header", "⚡ Smart Clips — Automatyczne powtórki zdarzeń"), this);
	hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	auto *hdr_row = new QHBoxLayout();
	hdr_row->addWidget(hdr);
	auto *badge = new QLabel(tr_text("PlayTape.Smart.Experimental", "Eksperymentalne"), this);
	badge->setStyleSheet("background-color: #2a2111; border: 1px solid #a16207; border-radius: 4px; padding: 2px 8px; color: #fbbf24; font-size: 12px; font-weight: 700;");
	hdr_row->addWidget(badge);
	hdr_row->addStretch(1);
	layout->addLayout(hdr_row);

	auto *desc = new QLabel(
		tr_text("PlayTape.Smart.Desc", "Automatycznie rejestruje i wycina kluczowe momenty gry (serie zabójstw, asy rundy, kradzieże smoka/barona) bez użycia skrótów klawiszowych (Valve GSI i Riot Live Client API)."),
		this);
	desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	desc->setWordWrap(true);
	layout->addWidget(desc);

	// DEC-9: warning first, then the opt-in that unlocks everything below.
	auto *warning = new QLabel(experimental_warning(), this);
	warning->setObjectName(QStringLiteral("PlayTapeSmartWarning"));
	warning->setWordWrap(true);
	warning->setStyleSheet("background-color: #2a2111; border: 1px solid #a16207; border-radius: 6px; padding: 10px 12px; color: #fde68a; font-size: 12px;");
	layout->addWidget(warning);

	m_ack_check = new QCheckBox(tr_text("PlayTape.Smart.Acknowledge", "Włącz funkcje eksperymentalne Smart Clips"), this);
	m_ack_check->setObjectName(QStringLiteral("PlayTapeSmartAck"));
	m_ack_check->setChecked(Config::instance().data().smart_clips_experimental_ack);
	m_ack_check->setStyleSheet("font-weight: 700; color: #fbbf24;");
	connect(m_ack_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_ack_toggled);
	layout->addWidget(m_ack_check);

	m_options = new QWidget(this);
	m_options->setObjectName(QStringLiteral("PlayTapeSmartOptions"));
	m_options->setStyleSheet("QCheckBox:disabled { color: #64748b; }");
	auto *options_layout = new QVBoxLayout(m_options);
	options_layout->setContentsMargins(0, 0, 0, 0);
	options_layout->setSpacing(12);
	layout->addWidget(m_options);

	// Master opt-in
	m_master_check = new QCheckBox(tr_text("PlayTape.Smart.Enable", "Włącz Smart Clips (automatyczne zapisywanie powtórek)"), this);
	m_master_check->setChecked(Config::instance().data().smart_clips_enabled);
	m_master_check->setStyleSheet("QCheckBox { font-weight: 700; color: #a855f7; } QCheckBox:disabled { color: #64748b; }");
	connect(m_master_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_master_toggled);
	options_layout->addWidget(m_master_check);

	// Games toggles row
	auto *games_toggles_layout = new QHBoxLayout();
	m_cs2_check = new QCheckBox("Counter-Strike 2 (Valve GSI)", this);
	m_cs2_check->setChecked(Config::instance().data().smart_cs2_enabled);
	connect(m_cs2_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_cs2_toggled);
	games_toggles_layout->addWidget(m_cs2_check);

	m_lol_check = new QCheckBox("League of Legends (Riot Live Client API)", this);
	m_lol_check->setChecked(Config::instance().data().smart_lol_enabled);
	connect(m_lol_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_lol_toggled);
	games_toggles_layout->addWidget(m_lol_check);

	m_dota2_check = new QCheckBox("Dota 2 (Valve GSI)", this);
	m_dota2_check->setChecked(Config::instance().data().smart_dota2_enabled);
	connect(m_dota2_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_dota2_toggled);
	games_toggles_layout->addWidget(m_dota2_check);
	games_toggles_layout->addStretch(1);
	options_layout->addLayout(games_toggles_layout);

	// Timing Controls Grid
	auto *timing_grid = new QGridLayout();
	timing_grid->setSpacing(8);

	// Pre-roll
	auto *pre_lbl = new QLabel(tr_text("PlayTape.Smart.PreRoll", "Czas przed zdarzeniem (Pre-roll):"), this);
	timing_grid->addWidget(pre_lbl, 0, 0);
	m_pre_slider = new QSlider(Qt::Horizontal, this);
	m_pre_slider->setRange(5, 30);
	m_pre_slider->setValue(Config::instance().data().smart_clip_pre_roll_seconds);
	timing_grid->addWidget(m_pre_slider, 0, 1);
	m_pre_spin = new QSpinBox(this);
	m_pre_spin->setRange(5, 30);
	m_pre_spin->setSuffix(" s");
	m_pre_spin->setValue(Config::instance().data().smart_clip_pre_roll_seconds);
	timing_grid->addWidget(m_pre_spin, 0, 2);
	connect(m_pre_slider, &QSlider::valueChanged, m_pre_spin, &QSpinBox::setValue);
	connect(m_pre_spin, &QSpinBox::valueChanged, m_pre_slider, &QSlider::setValue);
	connect(m_pre_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_pre_roll_changed);

	// Post-roll
	auto *post_lbl = new QLabel(tr_text("PlayTape.Smart.PostRoll", "Czas po zdarzeniu (Post-roll):"), this);
	timing_grid->addWidget(post_lbl, 1, 0);
	m_post_slider = new QSlider(Qt::Horizontal, this);
	m_post_slider->setRange(3, 20);
	m_post_slider->setValue(Config::instance().data().smart_clip_post_roll_seconds);
	timing_grid->addWidget(m_post_slider, 1, 1);
	m_post_spin = new QSpinBox(this);
	m_post_spin->setRange(3, 20);
	m_post_spin->setSuffix(" s");
	m_post_spin->setValue(Config::instance().data().smart_clip_post_roll_seconds);
	timing_grid->addWidget(m_post_spin, 1, 2);
	connect(m_post_slider, &QSlider::valueChanged, m_post_spin, &QSpinBox::setValue);
	connect(m_post_spin, &QSpinBox::valueChanged, m_post_slider, &QSlider::setValue);
	connect(m_post_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_post_roll_changed);

	// Cooldown
	auto *cd_lbl = new QLabel(tr_text("PlayTape.Smart.Cooldown", "Minimalny odstęp (Cooldown):"), this);
	timing_grid->addWidget(cd_lbl, 2, 0);
	m_cooldown_slider = new QSlider(Qt::Horizontal, this);
	m_cooldown_slider->setRange(10, 120);
	m_cooldown_slider->setValue(Config::instance().data().smart_clip_cooldown_seconds);
	timing_grid->addWidget(m_cooldown_slider, 2, 1);
	m_cooldown_spin = new QSpinBox(this);
	m_cooldown_spin->setRange(10, 120);
	m_cooldown_spin->setSuffix(" s");
	m_cooldown_spin->setValue(Config::instance().data().smart_clip_cooldown_seconds);
	timing_grid->addWidget(m_cooldown_spin, 2, 2);
	connect(m_cooldown_slider, &QSlider::valueChanged, m_cooldown_spin, &QSpinBox::setValue);
	connect(m_cooldown_spin, &QSpinBox::valueChanged, m_cooldown_slider, &QSlider::setValue);
	connect(m_cooldown_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_cooldown_changed);

	// Max per session
	auto *max_lbl = new QLabel(tr_text("PlayTape.Smart.MaxClips", "Limit klipów na sesję/mecz:"), this);
	timing_grid->addWidget(max_lbl, 3, 0);
	m_max_session_spin = new QSpinBox(this);
	m_max_session_spin->setRange(5, 50);
	m_max_session_spin->setValue(Config::instance().data().smart_clip_max_per_session);
	timing_grid->addWidget(m_max_session_spin, 3, 1, 1, 2);
	connect(m_max_session_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_max_session_changed);

	options_layout->addLayout(timing_grid);

	// Notifications
	m_notifications_check = new QCheckBox(tr_text("PlayTape.Smart.Notify", "Powiadamiaj w zasobniku po automatycznym zapisaniu Smart Clipa"), this);
	m_notifications_check->setChecked(Config::instance().data().smart_clip_notifications);
	connect(m_notifications_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_notifications_toggled);
	options_layout->addWidget(m_notifications_check);

	// Status & CS2 install button row
	auto *footer_row = new QHBoxLayout();
	m_status_lbl = new QLabel(tr_text("PlayTape.Smart.StatusInit", "Status: Inicjalizacja modułów telemetrycznych..."), this);
	m_status_lbl->setStyleSheet(
		"background-color: #12141a; border: 1px solid #232834; border-radius: 4px; padding: 6px 10px; color: #94a3b8; font-size: 11px;");
	footer_row->addWidget(m_status_lbl, 1);

	m_cs2_install_btn = new QPushButton(tr_text("PlayTape.Smart.InstallCs2", "Instaluj cfg CS2 GSI"), this);
	m_cs2_install_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_cs2_install_btn, &QPushButton::clicked, this, &SmartClipsSettingsPage::on_install_cs2_gsi_clicked);
	footer_row->addWidget(m_cs2_install_btn);

	m_dota2_install_btn = new QPushButton(tr_text("PlayTape.Smart.InstallDota2", "Instaluj cfg Dota 2 GSI"), this);
	m_dota2_install_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(m_dota2_install_btn, &QPushButton::clicked, this, &SmartClipsSettingsPage::on_install_dota2_gsi_clicked);
	footer_row->addWidget(m_dota2_install_btn);

	layout->addLayout(footer_row);
	refresh_state();
}

void SmartClipsSettingsPage::on_ack_toggled(bool checked)
{
	if (checked) {
		if (confirmation_dialog(this)->exec() != QMessageBox::Yes) {
			refresh_state();
			return;
		}
	}
	set_experimental_ack(checked);
}

std::unique_ptr<QMessageBox> SmartClipsSettingsPage::confirmation_dialog(QWidget *parent)
{
	auto box = std::make_unique<QMessageBox>(QMessageBox::Warning,
						 "PlayTape - Smart Clips", // PT_NO_LOC: product names
						 experimental_warning(), QMessageBox::Yes | QMessageBox::Cancel,
						 parent);
	box->setDefaultButton(QMessageBox::Cancel);
	box->button(QMessageBox::Yes)->setText(tr_text("PlayTape.Smart.AckConfirm", "Włącz"));
	return box;
}

void SmartClipsSettingsPage::set_experimental_ack(bool acknowledged)
{
	Config::instance().update([&](ConfigData &d) {
		d.smart_clips_experimental_ack = acknowledged;
		d.smart_clips_notice_pending = false;
		if (!acknowledged) {
			d.smart_clips_enabled = false;
		}
	});
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	refresh_state();
}

void SmartClipsSettingsPage::refresh_state()
{
	const bool acknowledged = Config::instance().data().smart_clips_experimental_ack;
	m_ack_check->blockSignals(true);
	m_ack_check->setChecked(acknowledged);
	m_ack_check->blockSignals(false);
	m_options->setEnabled(acknowledged);

	const bool master_enabled = Config::instance().data().smart_clips_active();
	if (m_master_check->isChecked() != master_enabled) {
		m_master_check->blockSignals(true);
		m_master_check->setChecked(master_enabled);
		m_master_check->blockSignals(false);
	}

	m_cs2_check->setEnabled(master_enabled);
	m_lol_check->setEnabled(master_enabled);
	m_dota2_check->setEnabled(master_enabled);
	m_pre_slider->setEnabled(master_enabled);
	m_pre_spin->setEnabled(master_enabled);
	m_post_slider->setEnabled(master_enabled);
	m_post_spin->setEnabled(master_enabled);
	m_cooldown_slider->setEnabled(master_enabled);
	m_cooldown_spin->setEnabled(master_enabled);
	m_max_session_spin->setEnabled(master_enabled);
	m_notifications_check->setEnabled(master_enabled);
	const bool cs2_cfg_installed = core::CS2GameEventProvider::is_gsi_config_installed();
	m_cs2_install_btn->setText(cs2_cfg_installed
					   ? tr_text("PlayTape.Smart.RemoveCs2", "Usuń cfg CS2 GSI")
					   : tr_text("PlayTape.Smart.InstallCs2", "Instaluj cfg CS2 GSI"));
	m_cs2_install_btn->setEnabled(master_enabled || cs2_cfg_installed);
	m_cs2_install_btn->setToolTip(cs2_cfg_installed
					      ? tr_text("PlayTape.Smart.RemoveCs2Tip",
							"Usuwa tylko plik gamestate_integration_playtape.cfg z folderu CS2.")
					      : tr_text("PlayTape.Smart.InstallCs2Tip",
							"Tworzy tylko plik gamestate_integration_playtape.cfg w folderze CS2."));

	// SC-08: same explicit Install/Remove pair for Dota 2.
	const bool dota2_cfg_installed = core::Dota2GameEventProvider::is_gsi_config_installed();
	m_dota2_install_btn->setText(dota2_cfg_installed
					     ? tr_text("PlayTape.Smart.RemoveDota2", "Usuń cfg Dota 2 GSI")
					     : tr_text("PlayTape.Smart.InstallDota2", "Instaluj cfg Dota 2 GSI"));
	m_dota2_install_btn->setEnabled(master_enabled || dota2_cfg_installed);
	m_dota2_install_btn->setToolTip(
		dota2_cfg_installed
			? tr_text("PlayTape.Smart.RemoveDota2Tip",
				  "Usuwa tylko plik gamestate_integration_playtape.cfg z folderu Dota 2.")
			: tr_text("PlayTape.Smart.InstallDota2Tip",
				  "Tworzy tylko plik gamestate_integration_playtape.cfg w folderze Dota 2."));

	auto &mgr = ServiceManager::instance().smart_clip_manager();
	QString status_qstr = master_enabled ? QString::fromStdString(mgr.combined_telemetry_status())
					     : tr_text("PlayTape.Smart.Off", "Wyłączone (Smart Clips są nieaktywne)");
	m_status_lbl->setText(status_qstr);
	emit status_changed(status_qstr, master_enabled);
}

void SmartClipsSettingsPage::simulate_active_status()
{
	if (m_master_check) {
		m_master_check->setChecked(true);
	}
	m_status_lbl->setStyleSheet(
		"background-color: #1a1625; border: 1px solid #a855f7; border-radius: 4px; padding: 6px 10px; color: #c084fc; font-size: 11px;");
	m_status_lbl->setText("⚡ Smart Clips: Aktywne nasłuchiwanie (CS2: 31337 • LoL: 2999) • Gotowy");
}

void SmartClipsSettingsPage::on_master_toggled(bool checked)
{
	if (!Config::instance().data().smart_clips_experimental_ack) {
		refresh_state();
		return;
	}
	Config::instance().update([&](ConfigData &d) { d.smart_clips_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	refresh_state();
}

void SmartClipsSettingsPage::on_cs2_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_cs2_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	refresh_state();
}

void SmartClipsSettingsPage::on_lol_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_lol_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	refresh_state();
}

void SmartClipsSettingsPage::on_dota2_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_dota2_enabled = checked; });
	ServiceManager::instance().smart_clip_manager().refresh_configuration();
	refresh_state();
}

void SmartClipsSettingsPage::on_pre_roll_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_pre_roll_seconds = value; });
}

void SmartClipsSettingsPage::on_post_roll_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_post_roll_seconds = value; });
}

void SmartClipsSettingsPage::on_cooldown_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_cooldown_seconds = value; });
}

void SmartClipsSettingsPage::on_max_session_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_max_per_session = value; });
}

void SmartClipsSettingsPage::on_notifications_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.smart_clip_notifications = checked; });
}

void SmartClipsSettingsPage::on_install_cs2_gsi_clicked()
{
	const bool installed = core::CS2GameEventProvider::is_gsi_config_installed();
	if (installed) {
		const auto answer = QMessageBox::question(
			this, "PlayTape - CS2 GSI",
			tr_text("PlayTape.Smart.ConfirmRemoveCs2",
				"Usunąć plik 'gamestate_integration_playtape.cfg' z folderu CS2?\n\n"
				"Spowoduje to zatrzymanie zdarzeń Smart Clips dla CS2."),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (answer != QMessageBox::Yes) {
			return;
		}
		if (core::CS2GameEventProvider::uninstall_gsi_config()) {
			QMessageBox::information(this, "PlayTape - CS2 GSI",
						 tr_text("PlayTape.Smart.Cs2Removed",
							 "Plik 'gamestate_integration_playtape.cfg' został usunięty z folderu CS2."));
		} else {
			QMessageBox::warning(this, "PlayTape - CS2 GSI",
					     tr_text("PlayTape.Smart.Cs2RemoveFailed",
						     "Nie udało się usunąć pliku z folderu CS2."));
		}
		refresh_state();
		return;
	}

	const auto answer = QMessageBox::question(
		this, "PlayTape - CS2 GSI",
		tr_text("PlayTape.Smart.ConfirmInstallCs2",
			"PlayTape utworzy plik 'gamestate_integration_playtape.cfg' w folderze CS2.\n\n"
			"Kontynuować?"),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
	if (answer != QMessageBox::Yes) {
		return;
	}
	bool ok = core::CS2GameEventProvider::install_gsi_config(
		core::SmartClipManager::effective_cs2_gsi_port(), core::SmartClipManager::ensure_cs2_gsi_token());
	if (ok) {
		QMessageBox::information(this, "PlayTape - CS2 GSI",
			tr_text("PlayTape.Smart.Cs2Installed",
				"Plik 'gamestate_integration_playtape.cfg' został utworzony w katalogu cfg CS2.\n\n"
				"Counter-Strike 2 będzie teraz wysyłać zdarzenia rozgrywki do PlayTape."));
	} else {
		QMessageBox::warning(this, "PlayTape - CS2 GSI",
			tr_text("PlayTape.Smart.Cs2NotFound",
				"Nie znaleziono folderu Counter-Strike 2.\n"
				"Uruchom CS2 raz przez Steam albo utwórz plik 'gamestate_integration_playtape.cfg' ręcznie w folderze 'game/csgo/cfg'."));
	}
	refresh_state();
}


void SmartClipsSettingsPage::on_install_dota2_gsi_clicked()
{
	const QString title = "PlayTape - Dota 2 GSI"; // PT_NO_LOC: product names
	if (core::Dota2GameEventProvider::is_gsi_config_installed()) {
		const auto answer = QMessageBox::question(
			this, title,
			tr_text("PlayTape.Smart.ConfirmRemoveDota2",
				"Usunąć plik 'gamestate_integration_playtape.cfg' z folderu Dota 2?\n\n"
				"Spowoduje to zatrzymanie zdarzeń Smart Clips dla Dota 2."),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (answer != QMessageBox::Yes) {
			return;
		}
		if (core::Dota2GameEventProvider::uninstall_gsi_config()) {
			QMessageBox::information(this, title,
						 tr_text("PlayTape.Smart.Dota2Removed",
							 "Plik 'gamestate_integration_playtape.cfg' został usunięty z folderu Dota 2."));
		} else {
			QMessageBox::warning(this, title,
					     tr_text("PlayTape.Smart.Dota2RemoveFailed", "Nie udało się usunąć pliku z folderu Dota 2."));
		}
		refresh_state();
		return;
	}

	const auto answer = QMessageBox::question(
		this, title,
		tr_text("PlayTape.Smart.ConfirmInstallDota2",
			"PlayTape utworzy plik 'gamestate_integration_playtape.cfg' w folderze Dota 2 "
			"(game/dota/cfg/gamestate_integration).\n\nKontynuować?"),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
	if (answer != QMessageBox::Yes) {
		return;
	}
	const bool ok = core::Dota2GameEventProvider::install_gsi_config(core::SmartClipManager::effective_cs2_gsi_port(),
									  core::SmartClipManager::ensure_cs2_gsi_token());
	if (ok) {
		QMessageBox::information(
			this, title,
			tr_text("PlayTape.Smart.Dota2Installed",
				"Plik 'gamestate_integration_playtape.cfg' został utworzony w folderze Dota 2.\n\n"
				"Dota 2 wysyła zdarzenia tylko z opcją uruchamiania -gamestateintegration: "
				"Steam → Dota 2 → Właściwości → Opcje uruchamiania."));
	} else {
		QMessageBox::warning(this, title,
				     tr_text("PlayTape.Smart.Dota2NotFound",
					     "Nie znaleziono folderu Dota 2.\n"
					     "Uruchom Dota 2 raz przez Steam albo utwórz plik 'gamestate_integration_playtape.cfg' "
					     "ręcznie w folderze 'game/dota/cfg/gamestate_integration'."));
	}
	refresh_state();
}

} // namespace playtape::frontend
