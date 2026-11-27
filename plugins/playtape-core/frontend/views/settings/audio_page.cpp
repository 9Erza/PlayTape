#include "frontend/views/settings/audio_page.hpp"

#include "core/audio_manager.hpp"
#include "frontend/tr_text.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

AudioSettingsPage::AudioSettingsPage(QWidget *parent) : QFrame(parent)
{
	setProperty("class", "PlayTapeCard");
	auto *layout = new QVBoxLayout(this);
	layout->setSpacing(12);

	auto *hdr = new QLabel(tr_text("PlayTape.Settings.AudioGroup", "Dźwięk, Mikrofon i Miksowanie"), this);
	hdr->setStyleSheet("font-weight: 700; color: #ffffff; font-size: 13px;");
	layout->addWidget(hdr);

	// Mic Device Row
	auto *mic_dev_row = new QHBoxLayout();
	auto *mic_dev_lbl = new QLabel(tr_text("PlayTape.Settings.MicDevice", "Urządzenie mikrofonu:"), this);
	mic_dev_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	mic_dev_row->addWidget(mic_dev_lbl);

	m_mic_device_combo = new QComboBox(this);
	m_mic_device_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	auto mic_devs = core::AudioManager::instance().get_available_microphones();
	for (const auto &dev : mic_devs) {
		m_mic_device_combo->addItem(QString::fromStdString(dev.name), QString::fromStdString(dev.id));
	}
	int cur_dev_idx =
		m_mic_device_combo->findData(QString::fromStdString(core::AudioManager::instance().get_mic_device_id()));
	if (cur_dev_idx >= 0) {
		m_mic_device_combo->setCurrentIndex(cur_dev_idx);
	}
	connect(m_mic_device_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_mic_device_changed);
	mic_dev_row->addWidget(m_mic_device_combo, 1);
	layout->addLayout(mic_dev_row);

	// Mic Hotkey Mode Row
	auto *mic_hotkey_row = new QHBoxLayout();
	auto *mic_hotkey_lbl =
		new QLabel(tr_text("PlayTape.Settings.MicHotkeyMode", "Tryb skrótu mikrofonu:"), this);
	mic_hotkey_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	mic_hotkey_row->addWidget(mic_hotkey_lbl);

	m_mic_hotkey_combo = new QComboBox(this);
	m_mic_hotkey_combo->addItem(
		tr_text("PlayTape.Settings.HotkeyToggle", "Przełącznik wyciszenia (Toggle Mute)"), "toggle");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTT", "Naciśnij, aby mówić (Push-to-Talk)"),
				    "ptt");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyPTM", "Naciśnij, aby wyciszyć (Push-to-Mute)"),
				    "ptm");
	m_mic_hotkey_combo->addItem(tr_text("PlayTape.Settings.HotkeyNone", "Brak (tylko przełącznik w mikserze)"),
				    "none");
	int cur_hotkey_idx = m_mic_hotkey_combo->findData(QString::fromStdString(
		core::mic_hotkey_mode_to_string(core::AudioManager::instance().get_mic_hotkey_mode())));
	if (cur_hotkey_idx >= 0) {
		m_mic_hotkey_combo->setCurrentIndex(cur_hotkey_idx);
	}
	connect(m_mic_hotkey_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_mic_hotkey_changed);
	mic_hotkey_row->addWidget(m_mic_hotkey_combo, 1);
	layout->addLayout(mic_hotkey_row);

	// Audio Track Mode Row
	auto *track_row = new QHBoxLayout();
	auto *track_lbl = new QLabel(tr_text("PlayTape.Settings.AudioTrackMode", "Tryb ścieżek audio:"), this);
	track_lbl->setStyleSheet("color: #cbd5e1; font-size: 12px; min-width: 140px;");
	track_row->addWidget(track_lbl);

	m_audio_track_combo = new QComboBox(this);
	m_audio_track_combo->addItem(
		tr_text("PlayTape.Settings.TrackStandard", "Standardowy miks Stereo AAC 48 kHz (Track 1)"), "standard");
	m_audio_track_combo->addItem(
		tr_text("PlayTape.Settings.TrackMulti",
			"Wielościeżkowy (Track 1 Miks • Track 2 Gra • Track 3 Mikrofon)"),
		"multitrack");
	int cur_track_idx =
		(core::AudioManager::instance().get_audio_track_mode() == core::AudioTrackMode::MultiTrack) ? 1 : 0;
	m_audio_track_combo->setCurrentIndex(cur_track_idx);
	connect(m_audio_track_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		&AudioSettingsPage::on_audio_track_changed);
	track_row->addWidget(m_audio_track_combo, 1);
	layout->addLayout(track_row);

	// Voice Preset Checkbox & Advanced Filters Button
	auto *preset_row = new QHBoxLayout();
	m_voice_preset_box = new QCheckBox(
		tr_text("PlayTape.Settings.VoicePreset", "Preset „Czysty Głos” (RNNoise + Kompresor + Limiter)"), this);
	m_voice_preset_box->setChecked(core::AudioManager::instance().is_voice_preset_enabled());
	connect(m_voice_preset_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_voice_preset_toggled);
	preset_row->addWidget(m_voice_preset_box);
	preset_row->addStretch(1);

	auto *filter_btn =
		new QPushButton(tr_text("PlayTape.Settings.FiltersBtn", "Zaawansowane filtry mikrofonu..."), this);
	filter_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(filter_btn, &QPushButton::clicked, this, [this]() { emit advanced_filters_requested(); });
	preset_row->addWidget(filter_btn);
	layout->addLayout(preset_row);

	// System Audio Privacy Checkbox
	m_system_audio_box = new QCheckBox(
		tr_text("PlayTape.Settings.SystemAudioEnable",
			"Rejestruj wszystkie dźwięki systemu (pulpit, przeglądarka, Discord) — domyślnie wyłączone dla prywatności"),
		this);
	m_system_audio_box->setChecked(core::AudioManager::instance().is_system_audio_enabled());
	connect(m_system_audio_box, &QCheckBox::toggled, this, &AudioSettingsPage::on_system_audio_toggled);
	layout->addWidget(m_system_audio_box);

	// AU-02: system audio also contains game audio when the game is captured separately.
	m_double_audio_warning = new QLabel(
		tr_text("PlayTape.Settings.DoubleAudioWarning",
			"Uwaga: dźwięk systemu zawiera też dźwięk gry, więc gra może być nagrana dwa razy "
			"(głośniej / efekt phasingu). Zostaw tylko dźwięk gry albo wyłącz dźwięk systemu."),
		this);
	m_double_audio_warning->setStyleSheet("color: #facc15; font-size: 11px; font-weight: 600; padding-left: 24px;");
	m_double_audio_warning->setWordWrap(true);
	m_double_audio_warning->setVisible(m_system_audio_box->isChecked());
	layout->addWidget(m_double_audio_warning);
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
	emit mixer_changed();
}

void AudioSettingsPage::on_voice_preset_toggled(bool checked)
{
	core::AudioManager::instance().apply_voice_preset(checked);
	emit mixer_changed();
}

} // namespace playtape::frontend
