#include "frontend/views/settings/application_page.hpp"

#include "core/config.hpp"
#include "core/notification_manager.hpp"
#include "core/playtape_version.hpp"
#include "frontend/about_dialog.hpp"
#include "frontend/tr_text.hpp"
#include "platform/windows/autostart_manager.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace playtape::frontend {

ApplicationSettingsPage::ApplicationSettingsPage(QWidget *parent) : QWidget(parent)
{
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(16);
	outer->setAlignment(Qt::AlignTop | Qt::AlignLeft);

	auto *form_host = new QWidget(this);
	form_host->setMaximumWidth(960);
	form_host->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	auto *form_layout = new QVBoxLayout(form_host);
	form_layout->setContentsMargins(0, 0, 0, 0);
	form_layout->setSpacing(16);
	outer->addWidget(form_host);

	// --- Interface mode card ---
	auto *ui_card = new QFrame(this);
	ui_card->setProperty("class", "PlayTapeCard");
	auto *ui_layout = new QVBoxLayout(ui_card);
	ui_layout->setSpacing(10);

	auto *ui_hdr = new QLabel(tr_text("PlayTape.Settings.InterfaceGroup", "Interfejs Użytkownika"), ui_card);
	ui_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	ui_layout->addWidget(ui_hdr);

	auto *mode_row = new QHBoxLayout();
	auto *mode_lbl = new QLabel(tr_text("PlayTape.Settings.UiMode", "Domyślny tryb interfejsu:"), ui_card);
	mode_row->addWidget(mode_lbl);

	m_ui_mode_combo = new QComboBox(ui_card);
	m_ui_mode_combo->setMaximumWidth(420);
	m_ui_mode_combo->addItem(tr_text("PlayTape.Settings.UiModePlayTape", "Nowoczesny PlayTape Gaming UI"));
	m_ui_mode_combo->addItem(tr_text("PlayTape.Settings.UiModeClassic", "Klasyczny OBS Studio"));
	m_ui_mode_combo->setCurrentIndex(Config::instance().data().classic_ui ? 1 : 0);
	connect(m_ui_mode_combo, &QComboBox::currentIndexChanged, this, &ApplicationSettingsPage::on_ui_mode_changed);
	mode_row->addWidget(m_ui_mode_combo, 1);
	ui_layout->addLayout(mode_row);

	m_preview_startup_check = new QCheckBox(
		tr_text("PlayTape.Settings.PreviewDefault", "Podgląd sceny włączony przy starcie"), ui_card);
	m_preview_startup_check->setChecked(Config::instance().data().preview_enabled);
	connect(m_preview_startup_check, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_preview_startup_toggled);
	ui_layout->addWidget(m_preview_startup_check);

	// A-04: Studio is an advanced mode, hidden by default.
	m_studio_visible_check = new QCheckBox(
		tr_text("PlayTape.Settings.StudioVisible",
			"Tryb zaawansowany: pokaż Studio (sceny i źródła) i skrót do klasycznego OBS"),
		ui_card);
	m_studio_visible_check->setChecked(Config::instance().data().studio_advanced_visible);
	connect(m_studio_visible_check, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_studio_visible_toggled);
	ui_layout->addWidget(m_studio_visible_check);

	// --- Application & background runtime card (M3-E) ---
	auto *bg_card = new QFrame(this);
	bg_card->setProperty("class", "PlayTapeCard");
	auto *bg_layout = new QVBoxLayout(bg_card);
	bg_layout->setSpacing(12);

	auto *bg_hdr = new QLabel(tr_text("PlayTape.Settings.BgGroup", "Aplikacja i Działanie w Tle"), bg_card);
	bg_hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	bg_layout->addWidget(bg_hdr);

	auto *bg_desc = new QLabel(
		tr_text("PlayTape.Settings.BgDesc",
			"Konfiguracja autostartu z systemem Windows, zachowania zasobnika systemowego oraz powiadomień."),
		bg_card);
	bg_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	bg_layout->addWidget(bg_desc);

	m_autostart_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.Autostart", "Uruchamiaj PlayTape razem ze startem systemu Windows"), bg_card);
	m_autostart_checkbox->setChecked(Config::instance().data().autostart_with_windows);
	connect(m_autostart_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_autostart_toggled);
	bg_layout->addWidget(m_autostart_checkbox);

	auto *min_indent_layout = new QHBoxLayout();
	min_indent_layout->setContentsMargins(24, 0, 0, 0);
	m_start_minimized_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.StartMinimized", "Uruchamiaj zminimalizowany do zasobnika systemowego"), bg_card);
	m_start_minimized_checkbox->setChecked(Config::instance().data().start_minimized_to_tray);
	connect(m_start_minimized_checkbox, &QCheckBox::toggled, this,
		&ApplicationSettingsPage::on_start_minimized_toggled);
	min_indent_layout->addWidget(m_start_minimized_checkbox);
	bg_layout->addLayout(min_indent_layout);

	auto *close_row = new QHBoxLayout();
	auto *close_lbl =
		new QLabel(tr_text("PlayTape.Settings.CloseAction", "Zachowanie przycisku zamknięcia (X):"), bg_card);
	close_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 220px;");
	close_row->addWidget(close_lbl);

	m_close_action_combo = new QComboBox(bg_card);
	m_close_action_combo->setMaximumWidth(520);
	m_close_action_combo->addItem(
		tr_text("PlayTape.Settings.CloseActionTray", "Minimalizuj do zasobnika systemowego (działa w tle)"), "tray");
	m_close_action_combo->addItem(tr_text("PlayTape.Settings.CloseActionExit", "Zakończ aplikację PlayTape"),
				      "exit");
	m_close_action_combo->setCurrentIndex(Config::instance().data().minimize_to_tray_on_close ? 0 : 1);
	connect(m_close_action_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&ApplicationSettingsPage::on_close_action_changed);
	close_row->addWidget(m_close_action_combo, 1);
	bg_layout->addLayout(close_row);

	auto *sep_notif = new QFrame(bg_card);
	sep_notif->setFrameShape(QFrame::HLine);
	sep_notif->setStyleSheet("color: #232838; margin: 4px 0;");
	bg_layout->addWidget(sep_notif);

	m_notifications_enabled_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.NotificationsEnabled", "Włącz powiadomienia w zasobniku systemowym"), bg_card);
	m_notifications_enabled_checkbox->setChecked(Config::instance().data().notifications_enabled);
	connect(m_notifications_enabled_checkbox, &QCheckBox::toggled, this,
		&ApplicationSettingsPage::on_notifications_toggled);
	bg_layout->addWidget(m_notifications_enabled_checkbox);

	auto *notif_indent_layout = new QVBoxLayout();
	notif_indent_layout->setContentsMargins(24, 0, 0, 0);
	notif_indent_layout->setSpacing(6);

	m_notify_saved_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.NotifySaved", "Powiadamiaj o pomyślnym zapisaniu powtórki"), bg_card);
	m_notify_saved_checkbox->setChecked(Config::instance().data().notify_on_replay_saved);
	m_notify_saved_checkbox->setEnabled(Config::instance().data().notifications_enabled);
	connect(m_notify_saved_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_notify_saved_toggled);
	notif_indent_layout->addWidget(m_notify_saved_checkbox);

	m_notify_errors_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.NotifyErrors",
			"Powiadamiaj o błędach i niskim poziomie miejsca na dysku (< 2 GB)"),
		bg_card);
	m_notify_errors_checkbox->setChecked(Config::instance().data().notify_on_errors);
	m_notify_errors_checkbox->setEnabled(Config::instance().data().notifications_enabled);
	connect(m_notify_errors_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_notify_errors_toggled);
	notif_indent_layout->addWidget(m_notify_errors_checkbox);

	bg_layout->addLayout(notif_indent_layout);

	// UX-01: confirmation / error sounds
	auto *sep_sound = new QFrame(bg_card);
	sep_sound->setFrameShape(QFrame::HLine);
	sep_sound->setStyleSheet("color: #232838; margin: 4px 0;");
	bg_layout->addWidget(sep_sound);

	auto *sound_hdr = new QLabel(tr_text("PlayTape.Settings.SoundGroup", "Dźwięki powiadomień"), bg_card);
	sound_hdr->setStyleSheet("font-weight: 700; color: #cbd5e1; font-size: 12px;");
	bg_layout->addWidget(sound_hdr);

	m_ingame_toast_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.IngameToast",
			"Pokazuj krótki komunikat „Klip zapisany” nad grą (nie zabiera fokusu)"),
		bg_card);
	m_ingame_toast_checkbox->setChecked(Config::instance().data().ingame_toast_enabled);
	connect(m_ingame_toast_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_ingame_toast_toggled);
	bg_layout->addWidget(m_ingame_toast_checkbox);

	m_sound_save_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.SoundOnSave", "Odtwarzaj dźwięk po zapisaniu klipu"), bg_card);
	m_sound_save_checkbox->setChecked(Config::instance().data().sound_on_save);
	connect(m_sound_save_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_sound_save_toggled);
	bg_layout->addWidget(m_sound_save_checkbox);

	m_sound_error_checkbox = new QCheckBox(
		tr_text("PlayTape.Settings.SoundOnError", "Odtwarzaj dźwięk przy błędzie zapisu"), bg_card);
	m_sound_error_checkbox->setChecked(Config::instance().data().sound_on_error);
	connect(m_sound_error_checkbox, &QCheckBox::toggled, this, &ApplicationSettingsPage::on_sound_error_toggled);
	bg_layout->addWidget(m_sound_error_checkbox);

	auto *sound_volume_row = new QHBoxLayout();
	auto *sound_volume_lbl =
		new QLabel(tr_text("PlayTape.Settings.SoundVolume", "Głośność dźwięków:"), bg_card);
	sound_volume_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 180px;");
	sound_volume_row->addWidget(sound_volume_lbl);

	m_sound_volume_slider = new QSlider(Qt::Horizontal, bg_card);
	m_sound_volume_slider->setMaximumWidth(360);
	m_sound_volume_slider->setRange(0, 100);
	m_sound_volume_slider->setValue(Config::instance().data().sound_volume);
	sound_volume_row->addWidget(m_sound_volume_slider, 1);

	m_sound_volume_spin = new QSpinBox(bg_card);
	m_sound_volume_spin->setMaximumWidth(120);
	m_sound_volume_spin->setRange(0, 100);
	m_sound_volume_spin->setSuffix(" %");
	m_sound_volume_spin->setValue(Config::instance().data().sound_volume);
	sound_volume_row->addWidget(m_sound_volume_spin);
	connect(m_sound_volume_slider, &QSlider::valueChanged, m_sound_volume_spin, &QSpinBox::setValue);
	connect(m_sound_volume_spin, &QSpinBox::valueChanged, m_sound_volume_slider, &QSlider::setValue);
	connect(m_sound_volume_spin, &QSpinBox::valueChanged, this, &ApplicationSettingsPage::on_sound_volume_changed);

	auto *test_sound_btn =
		new QPushButton(tr_text("PlayTape.Settings.SoundTest", "Testuj dźwięk"), bg_card);
	test_sound_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(test_sound_btn, &QPushButton::clicked, this, &ApplicationSettingsPage::on_test_sound_clicked);
	sound_volume_row->addWidget(test_sound_btn);
	bg_layout->addLayout(sound_volume_row);

	auto *sep_about = new QFrame(bg_card);
	sep_about->setFrameShape(QFrame::HLine);
	sep_about->setStyleSheet("color: #232838; margin: 4px 0;");
	bg_layout->addWidget(sep_about);

	auto *about_row = new QHBoxLayout();
	auto *ver_lbl = new QLabel(
		QString("PlayTape v%1 (%2%3)").arg(playtape::version(), playtape::commit_hash(), playtape::dirty_suffix()),
		bg_card);
	ver_lbl->setStyleSheet("color: #64748b; font-size: 11px;");
	about_row->addWidget(ver_lbl);
	about_row->addStretch(1);

	auto *wizard_btn = new QPushButton(tr_text("PlayTape.Settings.RunWizard", "Uruchom kreator konfiguracji"), bg_card);
	wizard_btn->setProperty("class", "PlayTapeSecondaryBtn");
	wizard_btn->setCursor(Qt::PointingHandCursor);
	connect(wizard_btn, &QPushButton::clicked, this, &ApplicationSettingsPage::first_run_wizard_requested);
	about_row->addWidget(wizard_btn);

	auto *about_btn = new QPushButton(tr_text("PlayTape.Settings.AboutBtn", "O programie PlayTape..."), bg_card);
	about_btn->setProperty("class", "PlayTapeSecondaryBtn");
	about_btn->setCursor(Qt::PointingHandCursor);
	connect(about_btn, &QPushButton::clicked, this, &ApplicationSettingsPage::on_about_clicked);
	about_row->addWidget(about_btn);

	bg_layout->addLayout(about_row);

	form_layout->addWidget(bg_card);
	form_layout->addWidget(ui_card);
}

void ApplicationSettingsPage::on_ui_mode_changed(int index)
{
	emit ui_mode_changed(index);
}

void ApplicationSettingsPage::on_preview_startup_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.preview_enabled = checked; });
}

void ApplicationSettingsPage::on_autostart_toggled(bool checked)
{
	if (checked && platform::AutostartManager::instance().is_dev_build()) {
		emit notification_requested(
			tr_text("PlayTape.App.DevAutostart", "Uwaga: PlayTape jest uruchomiony z folderu deweloperskiego. Autostart zarejestruje bieżącą ścieżkę kompilacji."));
	}

	platform::AutostartManager::instance().set_enabled(checked, Config::instance().data().start_minimized_to_tray);
	Config::instance().update([&](ConfigData &d) { d.autostart_with_windows = checked; });

	emit notification_requested(checked ? tr_text("PlayTape.App.AutostartOn", "Włączono autostart z systemem Windows.")
					    : tr_text("PlayTape.App.AutostartOff", "Wyłączono autostart z systemem Windows."));
}

void ApplicationSettingsPage::on_start_minimized_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.start_minimized_to_tray = checked; });

	if (Config::instance().data().autostart_with_windows) {
		platform::AutostartManager::instance().set_enabled(true, checked);
	}
	emit notification_requested(checked ? tr_text("PlayTape.App.StartMinOn", "PlayTape uruchomi się zminimalizowany do traya.")
					    : tr_text("PlayTape.App.StartMinOff", "PlayTape uruchomi się z otwartym oknem."));
}

void ApplicationSettingsPage::on_close_action_changed(int index)
{
	bool min_to_tray = (index == 0);
	Config::instance().update([&](ConfigData &d) { d.minimize_to_tray_on_close = min_to_tray; });

	emit notification_requested(min_to_tray ? tr_text("PlayTape.App.CloseToTray", "Przycisk X zminimalizuje aplikację do zasobnika systemowego.")
						: tr_text("PlayTape.App.CloseQuits", "Przycisk X zamknie aplikację PlayTape."));
}

void ApplicationSettingsPage::on_notifications_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.notifications_enabled = checked; });

	m_notify_saved_checkbox->setEnabled(checked);
	m_notify_errors_checkbox->setEnabled(checked);

	emit notification_requested(checked ? tr_text("PlayTape.App.NotifyOn", "Włączono powiadomienia w zasobniku systemowym.")
					    : tr_text("PlayTape.App.NotifyOff", "Wyłączono powiadomienia w zasobniku systemowym."));
}

void ApplicationSettingsPage::on_notify_saved_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.notify_on_replay_saved = checked; });
}

void ApplicationSettingsPage::on_notify_errors_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.notify_on_low_disk = checked; });
}

void ApplicationSettingsPage::on_ingame_toast_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.ingame_toast_enabled = checked; });
}

void ApplicationSettingsPage::on_sound_save_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.sound_on_save = checked; });
}

void ApplicationSettingsPage::on_sound_error_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.sound_on_error = checked; });
}

void ApplicationSettingsPage::on_sound_volume_changed(int value)
{
	Config::instance().update([&](ConfigData &d) { d.sound_volume = value; });
}

void ApplicationSettingsPage::on_test_sound_clicked()
{
	core::NotificationManager::instance().play_saved_sound(true);
}

void ApplicationSettingsPage::on_studio_visible_toggled(bool checked)
{
	Config::instance().update([&](ConfigData &d) { d.studio_advanced_visible = checked; });
	emit studio_visible_changed(checked);
}

void ApplicationSettingsPage::on_about_clicked()
{
	AboutDialog dlg(this);
	dlg.exec();
}

} // namespace playtape::frontend
