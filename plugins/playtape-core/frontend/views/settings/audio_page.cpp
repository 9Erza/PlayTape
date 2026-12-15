#include "frontend/views/settings/audio_page.hpp"

#include "core/audio_manager.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/views/settings/settings_widgets.hpp"
#include "frontend/workspace_theme.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace playtape::frontend {

namespace {

QHBoxLayout *make_volume_row(QWidget *parent, QSlider *&slider, QSpinBox *&spin, int percent)
{
	auto *row = new QHBoxLayout();
	slider = new QSlider(Qt::Horizontal, parent);
	slider->setRange(0, 200);
	slider->setValue(percent);
	row->addWidget(slider, 1);

	spin = new QSpinBox(parent);
	spin->setRange(0, 200);
	spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
	set_pt_class(spin, "ptValueSpin");
	spin->setAlignment(Qt::AlignRight);
	spin->setMaximumWidth(64);
	spin->setSuffix("%");
	spin->setValue(percent);
	row->addWidget(spin);

	QObject::connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
	QObject::connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);
	return row;
}

QLabel *make_hint(const QString &text, QWidget *parent)
{
	auto *hint = new QLabel(text, parent);
	hint->setWordWrap(true);
	set_pt_class(hint, "ptCaptionDim");
	return hint;
}

QLabel *make_section_header(const char *key, const char *fallback, QWidget *parent)
{
	auto *label = new QLabel(tr_text(key, fallback), parent);
	set_pt_class(label, "ptSectionTitle");
	return label;
}

} // namespace

AudioSettingsPage::AudioSettingsPage(QWidget *parent) : QFrame(parent)
{
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(16);
	outer->setAlignment(Qt::AlignTop);

	auto *form_host = new TwoColumns(this);
	outer->addWidget(form_host);

	// --- Game audio ---
	auto *game_card = new QFrame(form_host);
	game_card->setProperty("class", "PlayTapeCard");
	auto *game_layout = new QVBoxLayout(game_card);
	game_layout->setSpacing(10);
	game_layout->addWidget(make_section_header("PlayTape.Audio.GameGroup", "Dźwięk gry", game_card));

	m_game_status_label = new QLabel(
		QString::fromStdString(core::AudioManager::instance().get_game_audio_status_text()), game_card);
	m_game_status_label->setWordWrap(true);
	set_pt_class(m_game_status_label, "ptInfoText");
	game_layout->addWidget(m_game_status_label);

	auto *game_volume_row = new QHBoxLayout();
	auto *game_volume_lbl = new QLabel(tr_text("PlayTape.Audio.Volume", "Głośność:"), game_card);
	set_pt_class(game_volume_lbl, "ptFieldLabel"); game_volume_lbl->setMinimumWidth(140);
	game_volume_row->addWidget(game_volume_lbl);
	game_volume_row->addLayout(make_volume_row(game_card, m_game_volume_slider, m_game_volume_spin,
						   static_cast<int>(std::lround(
							   core::AudioManager::instance().get_game_audio_volume() * 100.0f))), 1);
	m_game_mute_box = new ToggleCheck(tr_text("PlayTape.Audio.Mute", "Wycisz"), game_card);
	m_game_mute_box->setChecked(core::AudioManager::instance().is_game_audio_muted());
	connect(m_game_mute_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_game_mute_toggled);
	game_layout->addLayout(game_volume_row);
	game_layout->addWidget(m_game_mute_box);

	auto *game_hint = new QLabel(
		tr_text("PlayTape.Audio.GameHint",
			"Dźwięk jest przechwytywany z procesu gry i trafia do klipu jako osobne źródło."),
		game_card);
	game_hint->setWordWrap(true);
	set_pt_class(game_hint, "ptCaptionDim");
	game_layout->addWidget(game_hint);
	connect(m_game_volume_spin, &QSpinBox::valueChanged, this, &AudioSettingsPage::on_game_volume_changed);
	form_host->add_left(game_card);

	// --- Microphone ---
	auto *mic_card = new QFrame(form_host);
	mic_card->setProperty("class", "PlayTapeCard");
	auto *mic_layout = new QVBoxLayout(mic_card);
	mic_layout->setSpacing(10);
	mic_layout->addWidget(make_section_header("PlayTape.Audio.MicGroup", "Mikrofon", mic_card));

	auto *mic_dev_row = new QHBoxLayout();
	auto *mic_dev_lbl = new QLabel(tr_text("PlayTape.Settings.MicDevice", "Urządzenie mikrofonu:"), mic_card);
	set_pt_class(mic_dev_lbl, "ptFieldLabel"); mic_dev_lbl->setMinimumWidth(140);
	mic_dev_row->addWidget(mic_dev_lbl);

	m_mic_device_combo = new QComboBox(mic_card);
	m_mic_device_combo->setMaximumWidth(480);
	auto mic_devs = core::AudioManager::instance().get_available_microphones();
	for (const auto &dev : mic_devs) {
		m_mic_device_combo->addItem(QString::fromStdString(dev.name), QString::fromStdString(dev.id));
	}
	const int cur_dev_idx =
		m_mic_device_combo->findData(QString::fromStdString(core::AudioManager::instance().get_mic_device_id()));
	if (cur_dev_idx >= 0) {
		m_mic_device_combo->setCurrentIndex(cur_dev_idx);
	}
	connect(m_mic_device_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_mic_device_changed);
	mic_dev_row->addWidget(m_mic_device_combo, 1);
	mic_layout->addLayout(mic_dev_row);

	auto *mic_volume_row = new QHBoxLayout();
	auto *mic_volume_lbl = new QLabel(tr_text("PlayTape.Audio.Volume", "Głośność:"), mic_card);
	set_pt_class(mic_volume_lbl, "ptFieldLabel"); mic_volume_lbl->setMinimumWidth(140);
	mic_volume_row->addWidget(mic_volume_lbl);
	mic_volume_row->addLayout(make_volume_row(mic_card, m_mic_volume_slider, m_mic_volume_spin,
						  static_cast<int>(std::lround(
							  core::AudioManager::instance().get_mic_volume() * 100.0f))), 1);
	m_mic_mute_box = new ToggleCheck(tr_text("PlayTape.Audio.Mute", "Wycisz"), mic_card);
	m_mic_mute_box->setChecked(core::AudioManager::instance().is_mic_muted());
	connect(m_mic_mute_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_mic_mute_toggled);
	mic_layout->addLayout(mic_volume_row);
	mic_layout->addWidget(m_mic_mute_box);

	auto *mic_hotkey_row = new QHBoxLayout();
	auto *mic_hotkey_lbl =
		new QLabel(tr_text("PlayTape.Settings.MicHotkeyMode", "Tryb skrótu mikrofonu:"), mic_card);
	set_pt_class(mic_hotkey_lbl, "ptFieldLabel"); mic_hotkey_lbl->setMinimumWidth(140);
	mic_hotkey_row->addWidget(mic_hotkey_lbl);

	m_mic_hotkey_combo = new QComboBox(mic_card);
	m_mic_hotkey_combo->setMaximumWidth(480);
	m_mic_hotkey_combo->addItem(
		tr_text("PlayTape.Settings.HotkeyToggle", "Przełącznik wyciszenia (Toggle Mute)"), "toggle");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTT", "Naciśnij, aby mówić (Push-to-Talk)"),
				    "ptt");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTM", "Naciśnij, aby wyciszyć (Push-to-Mute)"),
				    "ptm");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyNone", "Brak (tylko przełącznik w mikserze)"),
				    "none");
	const int cur_hotkey_idx = m_mic_hotkey_combo->findData(QString::fromStdString(
		core::mic_hotkey_mode_to_string(core::AudioManager::instance().get_mic_hotkey_mode())));
	if (cur_hotkey_idx >= 0) {
		m_mic_hotkey_combo->setCurrentIndex(cur_hotkey_idx);
	}
	connect(m_mic_hotkey_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_mic_hotkey_changed);
	mic_hotkey_row->addWidget(m_mic_hotkey_combo, 1);
	mic_layout->addLayout(mic_hotkey_row);

	m_voice_preset_box = new ToggleCheck(
		tr_text("PlayTape.Settings.VoicePreset", "Preset „Czysty Głos”"), mic_card);
	m_voice_preset_box->setChecked(core::AudioManager::instance().is_voice_preset_enabled());
	connect(m_voice_preset_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_voice_preset_toggled);
	mic_layout->addWidget(m_voice_preset_box);
	mic_layout->addWidget(make_hint(tr_text("PlayTape.Settings.VoicePresetHint", "RNNoise + kompresor + limiter"), mic_card));

	auto *filter_btn =
		new QPushButton(tr_text("PlayTape.Settings.FiltersBtn", "Zaawansowane filtry mikrofonu..."), mic_card);
	filter_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(filter_btn, &QPushButton::clicked, this, [this]() { emit advanced_filters_requested(); });
	filter_btn->setIcon(IconHelper::filters_icon(16, theme_color("@text@")));
	mic_layout->addWidget(filter_btn, 0, Qt::AlignLeft);
	connect(m_mic_volume_spin, &QSpinBox::valueChanged, this, &AudioSettingsPage::on_mic_volume_changed);
	form_host->add_right(mic_card);

	// --- System audio ---
	auto *system_card = new QFrame(form_host);
	system_card->setProperty("class", "PlayTapeCard");
	auto *system_layout = new QVBoxLayout(system_card);
	system_layout->setSpacing(10);
	system_layout->addWidget(make_section_header("PlayTape.Audio.SystemGroup", "Dźwięk systemu", system_card));

	m_system_audio_box = new ToggleCheck(
		tr_text("PlayTape.Settings.SystemAudioEnable", "Rejestruj wszystkie dźwięki systemu"),
		system_card);
	m_system_audio_box->setChecked(core::AudioManager::instance().is_system_audio_enabled());
	connect(m_system_audio_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_system_audio_toggled);
	system_layout->addWidget(m_system_audio_box);
	system_layout->addWidget(make_hint(
		tr_text("PlayTape.Settings.SystemAudioHint", "Pulpit, przeglądarka, Discord. Domyślnie wyłączone dla prywatności."),
		system_card));

	auto *system_volume_row = new QHBoxLayout();
	auto *system_volume_lbl = new QLabel(tr_text("PlayTape.Audio.Volume", "Głośność:"), system_card);
	set_pt_class(system_volume_lbl, "ptFieldLabel"); system_volume_lbl->setMinimumWidth(140);
	system_volume_row->addWidget(system_volume_lbl);
	system_volume_row->addLayout(make_volume_row(system_card, m_system_volume_slider, m_system_volume_spin,
						     static_cast<int>(std::lround(
							     core::AudioManager::instance().get_system_audio_volume() *
							     100.0f))), 1);
	m_system_mute_box = new ToggleCheck(tr_text("PlayTape.Audio.Mute", "Wycisz"), system_card);
	m_system_mute_box->setChecked(core::AudioManager::instance().is_system_audio_muted());
	connect(m_system_mute_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_system_mute_toggled);
	system_layout->addLayout(system_volume_row);
	system_layout->addWidget(m_system_mute_box);

	m_double_audio_warning = new QLabel(
		tr_text("PlayTape.Settings.DoubleAudioWarning",
			"Uwaga: dźwięk systemu zawiera też dźwięk gry, więc gra może być nagrana dwa razy "
			"(głośniej / efekt phasingu). Zostaw tylko dźwięk gry albo wyłącz dźwięk systemu."),
		system_card);
	set_pt_class(m_double_audio_warning, "ptWarnBox");
	m_double_audio_warning->setWordWrap(true);
	m_double_audio_warning->setVisible(m_system_audio_box->isChecked());
	system_layout->addWidget(m_double_audio_warning);
	const bool system_on = m_system_audio_box->isChecked();
	m_system_volume_slider->setEnabled(system_on);
	m_system_volume_spin->setEnabled(system_on);
	m_system_mute_box->setEnabled(system_on);
	connect(m_system_volume_spin, &QSpinBox::valueChanged, this,
		&AudioSettingsPage::on_system_volume_changed);
	form_host->add_left(system_card);

	// --- Audio tracks ---
	auto *track_card = new QFrame(form_host);
	track_card->setProperty("class", "PlayTapeCard");
	auto *track_layout = new QVBoxLayout(track_card);
	track_layout->setSpacing(10);
	track_layout->addWidget(make_section_header("PlayTape.Audio.TracksGroup", "Ścieżki audio", track_card));

	auto *track_row = new QHBoxLayout();
	auto *track_lbl = new QLabel(tr_text("PlayTape.Settings.AudioTrackMode", "Tryb ścieżek audio:"), track_card);
	set_pt_class(track_lbl, "ptFieldLabel"); track_lbl->setMinimumWidth(140);
	track_row->addWidget(track_lbl);

	m_audio_track_combo = new QComboBox(track_card);
	m_audio_track_combo->setMaximumWidth(480);
	m_audio_track_combo->addItem(
		tr_text("PlayTape.Settings.TrackStandard", "Standardowy miks Stereo AAC 48 kHz (Track 1)"), "standard");
	m_audio_track_combo->addItem(
		tr_text("PlayTape.Settings.TrackMulti",
			"Wielościeżkowy (Track 1 Miks • Track 2 Gra • Track 3 Mikrofon)"),
		"multitrack");
	m_audio_track_combo->setCurrentIndex(
		(core::AudioManager::instance().get_audio_track_mode() == core::AudioTrackMode::MultiTrack) ? 1 : 0);
	connect(m_audio_track_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_audio_track_changed);
	track_row->addWidget(m_audio_track_combo, 1);
	track_layout->addLayout(track_row);
	form_host->add_left(track_card);
}

void AudioSettingsPage::on_mic_device_changed(int index)
{
	QString dev_id = m_mic_device_combo->itemData(index).toString();
	core::AudioManager::instance().set_mic_device(dev_id.toStdString());
	emit mixer_changed();
}

void AudioSettingsPage::on_mic_hotkey_changed(int index)
{
	QString mode_str = m_mic_hotkey_combo->itemData(index).toString();
	core::AudioManager::instance().set_mic_hotkey_mode(core::mic_hotkey_mode_from_string(mode_str.toStdString()));
	emit mixer_changed();
}

void AudioSettingsPage::on_audio_track_changed(int index)
{
	QString mode_str = m_audio_track_combo->itemData(index).toString();
	core::AudioManager::instance().set_audio_track_mode(core::audio_track_mode_from_string(mode_str.toStdString()));
	emit mixer_changed();
}

void AudioSettingsPage::on_system_audio_toggled(bool checked)
{
	core::AudioManager::instance().set_system_audio_enabled(checked);
	if (m_double_audio_warning) {
		m_double_audio_warning->setVisible(checked);
	}
	if (m_system_mute_box) {
		m_system_mute_box->setEnabled(checked);
	}
	if (m_system_volume_slider) {
		m_system_volume_slider->setEnabled(checked);
	}
	if (m_system_volume_spin) {
		m_system_volume_spin->setEnabled(checked);
	}
	emit mixer_changed();
}

void AudioSettingsPage::on_voice_preset_toggled(bool checked)
{
	core::AudioManager::instance().apply_voice_preset(checked);
	emit mixer_changed();
}

void AudioSettingsPage::on_game_volume_changed(int value)
{
	core::AudioManager::instance().set_game_audio_volume(static_cast<float>(value) / 100.0f);
	emit mixer_changed();
}

void AudioSettingsPage::on_mic_volume_changed(int value)
{
	core::AudioManager::instance().set_mic_volume(static_cast<float>(value) / 100.0f);
	emit mixer_changed();
}

void AudioSettingsPage::on_system_volume_changed(int value)
{
	core::AudioManager::instance().set_system_audio_volume(static_cast<float>(value) / 100.0f);
	emit mixer_changed();
}

void AudioSettingsPage::on_game_mute_toggled(bool muted)
{
	core::AudioManager::instance().set_game_audio_muted(muted);
	emit mixer_changed();
}

void AudioSettingsPage::on_mic_mute_toggled(bool muted)
{
	core::AudioManager::instance().set_mic_muted(muted);
	emit mixer_changed();
}

void AudioSettingsPage::on_system_mute_toggled(bool muted)
{
	core::AudioManager::instance().set_system_audio_muted(muted);
	emit mixer_changed();
}

} // namespace playtape::frontend
