#include "audio_mixer_card.hpp"
#include "icon_helper.hpp"
#include "mixer_channel_strip.hpp"
#include "mixer_side_panel.hpp"
#include "pt_style.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"
#include "../core/audio_manager.hpp"

#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QHideEvent>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QTimer>

namespace playtape::frontend {

namespace {

using Tone = MixerChannelStrip::Tone;

// Below this width the side panel goes under the channels.
constexpr int k_side_by_side = 1050;

QLabel *make_device_label(const QString &text, QWidget *parent)
{
	auto *label = new QLabel(text, parent);
	label->setTextFormat(Qt::PlainText);
	label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	set_pt_class(label, "ptMixerDevice");
	return label;
}

} // namespace

AudioMixerCard::AudioMixerCard(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeAudioMixerCard");
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(14);
	build_header(column);

	m_body = new QBoxLayout(QBoxLayout::LeftToRight);
	m_body->setSpacing(14);
	auto *strips = new QBoxLayout(QBoxLayout::LeftToRight);
	strips->setSpacing(14);
	build_strips(strips);
	m_body->addLayout(strips, 1);
	m_side = new MixerSidePanel(this);
	m_side->setFixedWidth(320);
	m_body->addWidget(m_side);
	column->addLayout(m_body, 1);

	m_meter_timer = new QTimer(this);
	m_meter_timer->setInterval(40); // 25 Hz
	connect(m_meter_timer, &QTimer::timeout, this, &AudioMixerCard::refresh_meter_levels);
	// UX-22c: no idle 25 Hz timer while the mixer is hidden; showEvent starts it.

	refresh_mixer_state();
}

void AudioMixerCard::build_header(QVBoxLayout *column)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(12);
	auto *title = new QLabel(tr_text("PlayTape.Nav.MixerPage", "Mikser"), this);
	title->setObjectName("PlayTapeMixerPageTitle");
	row->addWidget(title);
	auto *subtitle =
		new QLabel(tr_text("PlayTape.Mixer.LiveSubtitle", "Poziomy na żywo · zmiany działają od razu"), this);
	set_pt_class(subtitle, "ptMixerSubtitle");
	subtitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	row->addWidget(subtitle, 1);
	auto *settings = new QPushButton(IconHelper::settings_icon(14, theme_color("@accent@")),
					 tr_text("PlayTape.Mixer.AudioSettings", "Ustawienia dźwięku"), this);
	settings->setObjectName("PlayTapeMixerSettings");
	set_pt_class(settings, "PlayTapeLinkBtn");
	settings->setCursor(Qt::PointingHandCursor);
	connect(settings, &QPushButton::clicked, this, &AudioMixerCard::open_audio_settings_requested);
	row->addWidget(settings);
	column->addLayout(row);
}

void AudioMixerCard::build_strips(QBoxLayout *row)
{
	const QColor accent = theme_color("@accent@");
	m_game_device = make_device_label({}, this);
	m_game = new MixerChannelStrip("Game", IconHelper::gamepad_icon(18, accent),
				       tr_text("PlayTape.Mixer.GameTitle", "Gra"), m_game_device, this);
	m_mic_device = new QComboBox(this);
	m_mic_device->setObjectName("PlayTapeMixerMicDevice");
	m_mic_device->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	m_mic_device->setAccessibleName(tr_text("PlayTape.Settings.MicDevice", "Urządzenie mikrofonu:"));
	m_mic = new MixerChannelStrip("Mic", IconHelper::mic_icon(false, 18, accent),
				      tr_text("PlayTape.Mixer.MicTitle", "Mikrofon"), m_mic_device, this);
	m_system = new MixerChannelStrip(
		"System", IconHelper::source_icon(QStringLiteral("monitor_capture"), 18, accent),
		tr_text("PlayTape.Mixer.SystemTitle", "System"),
		make_device_label(tr_text("PlayTape.Mixer.DefaultOutput", "Domyślne urządzenie wyjściowe"), this), this);
	for (auto *strip : {m_game, m_mic, m_system}) row->addWidget(strip, 1);

	auto &audio = core::AudioManager::instance();
	connect(m_game, &MixerChannelStrip::volume_changed, this,
		[&audio](float volume) { audio.set_game_audio_volume(volume); });
	connect(m_mic, &MixerChannelStrip::volume_changed, this,
		[&audio](float volume) { audio.set_mic_volume(volume); });
	connect(m_system, &MixerChannelStrip::volume_changed, this,
		[&audio](float volume) { audio.set_system_audio_volume(volume); });
	connect(m_game, &MixerChannelStrip::mute_clicked, this, [this, &audio]() {
		audio.set_game_audio_muted(!audio.is_game_audio_muted());
		refresh_mixer_state();
	});
	connect(m_mic, &MixerChannelStrip::mute_clicked, this, [this, &audio]() {
		audio.set_mic_enabled(!audio.is_mic_enabled());
		refresh_mixer_state();
	});
	connect(m_system, &MixerChannelStrip::mute_clicked, this, [this, &audio]() {
		audio.set_system_audio_enabled(!audio.is_system_audio_enabled());
		refresh_mixer_state();
	});
	connect(m_mic->add_filters_button(), &QPushButton::clicked, this, &AudioMixerCard::on_mic_filters_clicked);
	connect(m_mic_device, &QComboBox::activated, this, [this, &audio](int index) {
		audio.set_mic_device(m_mic_device->itemData(index).toString().toStdString());
		refresh_mixer_state();
	});
}

// Enumerating devices is not free: only when the mixer appears.
void AudioMixerCard::populate_microphones()
{
	auto &audio = core::AudioManager::instance();
	const QSignalBlocker blocker(m_mic_device);
	m_mic_device->clear();
	for (const auto &device : audio.get_available_microphones()) {
		m_mic_device->addItem(QString::fromStdString(device.name), QString::fromStdString(device.id));
	}
	m_mic_device->setCurrentIndex(m_mic_device->findData(QString::fromStdString(audio.get_mic_device_id())));
}

void AudioMixerCard::set_meter_updates_enabled(bool enabled)
{
	if (!m_meter_timer) {
		return;
	}
	const bool should_run = enabled && isVisible();
	if (should_run && !m_meter_timer->isActive()) {
		m_meter_timer->start(40);
	} else if (!should_run && m_meter_timer->isActive()) {
		m_meter_timer->stop();
		for (auto *strip : {m_game, m_mic, m_system}) strip->reset_levels();
	}
}

bool AudioMixerCard::meter_updates_active() const
{
	return m_meter_timer && m_meter_timer->isActive();
}

void AudioMixerCard::showEvent(QShowEvent *event)
{
	QFrame::showEvent(event);
	populate_microphones();
	refresh_mixer_state(); // the workspace timer skips a mixer that is not on screen
	m_meter_timer->start(40);
}

void AudioMixerCard::hideEvent(QHideEvent *event)
{
	set_meter_updates_enabled(false);
	QFrame::hideEvent(event);
}

void AudioMixerCard::resizeEvent(QResizeEvent *event)
{
	QFrame::resizeEvent(event);
	const bool narrow = event->size().width() < k_side_by_side;
	m_body->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
	m_side->setMinimumWidth(narrow ? 0 : 320);
	m_side->setMaximumWidth(narrow ? QWIDGETSIZE_MAX : 320);
}

void AudioMixerCard::refresh_game()
{
	auto &audio = core::AudioManager::instance();
	m_game->set_volume(audio.get_game_audio_volume());
	const bool muted = audio.is_game_audio_muted();
	m_game->set_recording(!muted, tr_text("PlayTape.Mixer.GameMuteTip", "Wycisz / włącz dźwięk gry"));

	const std::string status = audio.get_game_audio_status_text();
	const QString full = QString::fromStdString(status);
	m_game_device->setText(full);
	m_game_device->setToolTip(full);
	const QString tip = QString(tr_text("PlayTape.Mixer.StatusFullTip", "Pełny stan: %1")).arg(full);
	if (muted) {
		m_game->set_status(Tone::Warn, tr_text("PlayTape.Mixer.Muted", "Wyciszony"), tip);
	} else if (status.rfind("Aktywne", 0) == 0) {
		m_game->set_status(Tone::Ok, tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"), tip);
	} else {
		m_game->set_status(Tone::Idle, tr_text("PlayTape.Mixer.WaitingShort", "Czeka"), tip);
	}
}

void AudioMixerCard::refresh_mic()
{
	auto &audio = core::AudioManager::instance();
	m_mic->set_volume(audio.get_mic_volume());
	const bool enabled = audio.is_mic_enabled();
	m_mic->set_recording(enabled, tr_text("PlayTape.Mixer.MicMuteTip", "Włącz lub wycisz mikrofon"));
	if (!audio.is_mic_device_connected()) {
		m_mic->set_status(Tone::Error, tr_text("PlayTape.Mixer.DisconnectedShort", "Brak"),
				  tr_text("PlayTape.Mixer.Disconnected", "Odłączony"));
	} else if (!enabled) {
		m_mic->set_status(Tone::Idle, tr_text("PlayTape.Mixer.OffShort", "Wył."),
				  tr_text("PlayTape.Mixer.Off", "Wyłączony"));
	} else if (audio.is_mic_muted()) {
		const QString muted = tr_text("PlayTape.Mixer.Muted", "Wyciszony");
		m_mic->set_status(Tone::Warn, muted, muted);
	} else {
		const QString active = tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny");
		m_mic->set_status(Tone::Ok, active, active);
	}
}

void AudioMixerCard::refresh_system()
{
	auto &audio = core::AudioManager::instance();
	m_system->set_volume(audio.get_system_audio_volume());
	const bool enabled = audio.is_system_audio_enabled();
	m_system->set_recording(
		enabled, tr_text("PlayTape.Mixer.SystemMuteTip", "Przełącz nagrywanie dźwięków systemu/pulpitu"));
	if (enabled) {
		const QString active = tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny");
		m_system->set_status(Tone::Ok, active, active);
	} else {
		m_system->set_status(Tone::Idle, tr_text("PlayTape.Mixer.OffShort", "Wył."),
				     tr_text("PlayTape.Mixer.OffPrivacy", "Wyłączony (prywatność)"));
	}
}

void AudioMixerCard::refresh_mixer_state()
{
	refresh_game();
	refresh_mic();
	refresh_system();
	m_side->refresh();
}

void AudioMixerCard::refresh_meter_levels()
{
	if (!isVisible()) {
		return;
	}
	auto &audio = core::AudioManager::instance();
	m_game->set_levels(audio.get_game_audio_levels(), audio.is_game_audio_muted());
	m_mic->set_levels(audio.get_mic_levels(), !audio.is_mic_enabled() || audio.is_mic_muted());
	m_system->set_levels(audio.get_system_audio_levels(),
			     !audio.is_system_audio_enabled() || audio.is_system_audio_muted());
}

void AudioMixerCard::on_mic_filters_clicked()
{
	auto &audio = core::AudioManager::instance();

	QDialog dlg(this);
	dlg.setWindowTitle(tr_text("PlayTape.Mixer.FiltersTitle", "Filtry mikrofonu — PlayTape"));
	set_pt_class(&dlg, "ptMixerDialog");
	dlg.setMinimumWidth(340);

	auto *layout = new QVBoxLayout(&dlg);
	layout->setContentsMargins(16, 16, 16, 16);
	layout->setSpacing(12);

	auto *preset_box = new QCheckBox(tr_text("PlayTape.Mixer.CleanVoicePreset", "<b>Preset „Czysty Głos” (Zalecane)</b>"), &dlg);
	preset_box->setChecked(audio.is_voice_preset_enabled());
	set_pt_class(preset_box, "ptAccentCheck");
	layout->addWidget(preset_box);

	auto *info = new QLabel(tr_text("PlayTape.Mixer.CleanVoiceInfo", "Automatycznie aktywuje filtr redukcji szumów (RNNoise), kompresor głosu oraz limiter przesterowań."), &dlg);
	info->setWordWrap(true);
	set_pt_class(info, "ptInfoText");
	layout->addWidget(info);

	auto *div = new QFrame(&dlg);
	div->setFrameShape(QFrame::HLine);
	set_pt_class(div, "ptDivider");
	layout->addWidget(div);

	auto *ns_box = new QCheckBox(tr_text("PlayTape.Mixer.NoiseSuppression", "Redukcja szumów (Noise Suppression — RNNoise)"), &dlg);
	ns_box->setChecked(audio.is_filter_enabled("noise_suppress_filter"));
	layout->addWidget(ns_box);

	auto *comp_box = new QCheckBox(tr_text("PlayTape.Mixer.Compressor", "Kompresor głosu (Compressor 4:1, -18 dB)"), &dlg);
	comp_box->setChecked(audio.is_filter_enabled("compressor_filter"));
	layout->addWidget(comp_box);

	auto *gate_box = new QCheckBox(tr_text("PlayTape.Mixer.NoiseGate", "Bramka szumów (Noise Gate)"), &dlg);
	gate_box->setChecked(audio.is_filter_enabled("noise_gate_filter"));
	layout->addWidget(gate_box);

	auto *lim_box = new QCheckBox(tr_text("PlayTape.Mixer.Limiter", "Limiter przesterowań (-2.0 dB)"), &dlg);
	lim_box->setChecked(audio.is_filter_enabled("limiter_filter"));
	layout->addWidget(lim_box);

	connect(preset_box, &QCheckBox::toggled, [&](bool checked) {
		audio.apply_voice_preset(checked);
		ns_box->setChecked(checked);
		comp_box->setChecked(checked);
		lim_box->setChecked(checked);
	});

	connect(ns_box, &QCheckBox::toggled, [&](bool c) { audio.set_filter_enabled("noise_suppress_filter", c); });
	connect(comp_box, &QCheckBox::toggled, [&](bool c) { audio.set_filter_enabled("compressor_filter", c); });
	connect(gate_box, &QCheckBox::toggled, [&](bool c) { audio.set_filter_enabled("noise_gate_filter", c); });
	connect(lim_box, &QCheckBox::toggled, [&](bool c) { audio.set_filter_enabled("limiter_filter", c); });

	auto *close_btn = new QPushButton(tr_text("PlayTape.About.Close", "Zamknij"), &dlg);
	set_pt_class(close_btn, "ptDialogBtn");
	connect(close_btn, &QPushButton::clicked, &dlg, &QDialog::accept);
	layout->addWidget(close_btn);

	dlg.exec();
	refresh_mixer_state();
}

} // namespace playtape::frontend
