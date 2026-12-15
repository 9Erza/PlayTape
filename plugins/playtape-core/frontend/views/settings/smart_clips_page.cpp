#include "frontend/views/settings/smart_clips_page.hpp"

#include "core/config.hpp"
#include "core/cs2_gsi_provider.hpp"
#include "core/dota2_gsi_provider.hpp"
#include "core/service_manager.hpp"
#include "core/smart_clip_manager.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/views/settings/settings_widgets.hpp"
#include "frontend/workspace_theme.hpp"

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

struct TimingSpec {
	QString label;
	int min;
	int max;
	int value;
};

struct TimingRow {
	QSlider *slider;
	QSpinBox *spin;
};

// Label, slider and value box of one timing row; slider and box follow each other.
TimingRow add_timing_row(QWidget *parent, QGridLayout *grid, int row, const TimingSpec &spec)
{
	grid->addWidget(new QLabel(spec.label, parent), row, 0);
	auto *slider = new QSlider(Qt::Horizontal, parent);
	slider->setRange(spec.min, spec.max);
	slider->setValue(spec.value);
	grid->addWidget(slider, row, 1);
	auto *spin = new QSpinBox(parent);
	spin->setRange(spec.min, spec.max);
	spin->setSuffix(" s");
	spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
	spin->setAlignment(Qt::AlignRight);
	spin->setMaximumWidth(56);
	set_pt_class(spin, "ptValueSpin");
	spin->setValue(spec.value);
	grid->addWidget(spin, row, 2);
	QObject::connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
	QObject::connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);
	return {slider, spin};
}

} // namespace

SmartClipsSettingsPage::SmartClipsSettingsPage(QWidget *parent) : QFrame(parent)
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(16);

	// DEC-9: warning first, then the opt-in that unlocks everything below.
	auto *warning = new QLabel(experimental_warning(), this);
	warning->setObjectName(QStringLiteral("PlayTapeSmartWarning"));
	warning->setWordWrap(true);
	set_pt_class(warning, "ptWarnBox");
	layout->addWidget(warning);

	m_ack_check = new ToggleCheck(tr_text("PlayTape.Smart.Acknowledge", "Włącz funkcje eksperymentalne Smart Clips"), this);
	m_ack_check->setObjectName(QStringLiteral("PlayTapeSmartAck"));
	m_ack_check->setChecked(Config::instance().data().smart_clips_experimental_ack);
	connect(m_ack_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_ack_toggled);
	layout->addWidget(m_ack_check);

	auto *columns = new TwoColumns(this);
	m_options = columns;
	m_options->setObjectName(QStringLiteral("PlayTapeSmartOptions"));
	layout->addWidget(m_options);

	auto make_card = [this](const char *key, const char *fallback, QFrame *&card) {
		card = new QFrame(this);
		card->setProperty("class", "PlayTapeCard");
		auto *card_layout = new QVBoxLayout(card);
		card_layout->setSpacing(10);
		auto *header = new QLabel(tr_text(key, fallback), card);
		set_pt_class(header, "ptSectionTitle");
		card_layout->addWidget(header);
		return card_layout;
	};
	QFrame *events_card = nullptr;
	QFrame *games_card = nullptr;
	auto *options_layout = make_card("PlayTape.Smart.EventsGroup", "Zapisywanie zdarzeń", events_card);
	auto *games_layout = make_card("PlayTape.Smart.GamesGroup", "Gry i integracje", games_card);
	columns->add_left(events_card);
	columns->add_right(games_card);

	// Master opt-in
	m_master_check = new ToggleCheck(tr_text("PlayTape.Smart.Enable", "Włącz Smart Clips"), this);
	m_master_check->setChecked(Config::instance().data().smart_clips_enabled);
	connect(m_master_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_master_toggled);
	options_layout->addWidget(m_master_check);

	// Games toggles row
	m_cs2_check = new ToggleCheck("Counter-Strike 2 (Valve GSI)", this);
	m_cs2_check->setChecked(Config::instance().data().smart_cs2_enabled);
	connect(m_cs2_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_cs2_toggled);
	games_layout->addWidget(m_cs2_check);

	m_lol_check = new ToggleCheck("League of Legends (Riot Live Client API)", this);
	m_lol_check->setChecked(Config::instance().data().smart_lol_enabled);
	connect(m_lol_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_lol_toggled);
	games_layout->addWidget(m_lol_check);

	m_dota2_check = new ToggleCheck("Dota 2 (Valve GSI)", this);
	m_dota2_check->setChecked(Config::instance().data().smart_dota2_enabled);
	connect(m_dota2_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_dota2_toggled);
	games_layout->addWidget(m_dota2_check);

	// Timing Controls Grid
	auto *timing_grid = new QGridLayout();
	timing_grid->setSpacing(8);

	auto pre = add_timing_row(this, timing_grid, 0,
				  {tr_text("PlayTape.Smart.PreRoll", "Czas przed zdarzeniem (Pre-roll):"), 5, 30,
				   static_cast<int>(Config::instance().data().smart_clip_pre_roll_seconds)});
	m_pre_slider = pre.slider;
	m_pre_spin = pre.spin;
	connect(m_pre_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_pre_roll_changed);

	auto post = add_timing_row(this, timing_grid, 1,
				   {tr_text("PlayTape.Smart.PostRoll", "Czas po zdarzeniu (Post-roll):"), 3, 20,
				    static_cast<int>(Config::instance().data().smart_clip_post_roll_seconds)});
	m_post_slider = post.slider;
	m_post_spin = post.spin;
	connect(m_post_spin, &QSpinBox::valueChanged, this, &SmartClipsSettingsPage::on_post_roll_changed);

	auto cooldown = add_timing_row(this, timing_grid, 2,
				       {tr_text("PlayTape.Smart.Cooldown", "Minimalny odstęp (Cooldown):"), 10, 120,
					static_cast<int>(Config::instance().data().smart_clip_cooldown_seconds)});
	m_cooldown_slider = cooldown.slider;
	m_cooldown_spin = cooldown.spin;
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
	m_notifications_check = new ToggleCheck(tr_text("PlayTape.Smart.Notify", "Powiadamiaj po zapisaniu"), this);
	m_notifications_check->setChecked(Config::instance().data().smart_clip_notifications);
	connect(m_notifications_check, &QCheckBox::toggled, this, &SmartClipsSettingsPage::on_notifications_toggled);
	options_layout->addWidget(m_notifications_check);

	// Status & CS2 install button row
	auto *footer_row = new QVBoxLayout(); // one under the other: side by side they are wider than a compact window
	footer_row->setSpacing(8);
	m_status_lbl = new QLabel(tr_text("PlayTape.Smart.StatusInit", "Status: Inicjalizacja modułów telemetrycznych..."), this);
	set_pt_class(m_status_lbl, "ptDiagBox");
	m_status_lbl->setWordWrap(true);
	games_layout->addWidget(m_status_lbl);

	m_cs2_install_btn = new QPushButton(tr_text("PlayTape.Smart.InstallCs2", "Instaluj cfg CS2 GSI"), this);
	m_cs2_install_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_cs2_install_btn->setIcon(IconHelper::download_icon(16, theme_color("@text@")));
	connect(m_cs2_install_btn, &QPushButton::clicked, this, &SmartClipsSettingsPage::on_install_cs2_gsi_clicked);
	footer_row->addWidget(m_cs2_install_btn, 0, Qt::AlignLeft);

	m_dota2_install_btn = new QPushButton(tr_text("PlayTape.Smart.InstallDota2", "Instaluj cfg Dota 2 GSI"), this);
	m_dota2_install_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_dota2_install_btn->setIcon(IconHelper::download_icon(16, theme_color("@text@")));
	connect(m_dota2_install_btn, &QPushButton::clicked, this, &SmartClipsSettingsPage::on_install_dota2_gsi_clicked);
	footer_row->addWidget(m_dota2_install_btn, 0, Qt::AlignLeft);

	games_layout->addLayout(footer_row);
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
	set_pt_class(m_status_lbl, "ptDiagBox");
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
