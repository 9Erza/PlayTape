#include "audio_mixer_card.hpp"
#include "tr_text.hpp"
#include "audio_meter_widget.hpp"
#include "icon_helper.hpp"
#include "../core/audio_manager.hpp"
#include "../core/logger.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QDialog>
#include <QCheckBox>
#include <QHideEvent>
#include <QShowEvent>
#include <cmath>

namespace playtape::frontend {

namespace {

QString format_vol_text(float vol)
{
	int pct = static_cast<int>(std::round(vol * 100.0f));
	if (vol <= 0.0001f) {
		return QString::number(pct) + "% • -inf dB";
	}
	float db = 20.0f * std::log10(vol);
	if (vol > 1.001f) {
		return QString::number(pct) + "% • +" + QString::number(db, 'f', 1) + " dB (Boost)";
	}
	return QString::number(pct) + "% • " + QString::number(db, 'f', 1) + " dB";
}

QString format_vol_label(float vol)
{
	return QString::number(static_cast<int>(std::round(vol * 100.0f))) + "%";
}

void set_volume_label(QLabel *label, float vol)
{
	label->setText(format_vol_label(vol));
	label->setToolTip(format_vol_text(vol));
}

} // namespace

AudioMixerCard::AudioMixerCard(QWidget *parent)
	: QFrame(parent)
{
	setup_ui();

	m_meter_timer = new QTimer(this);
	m_meter_timer->setInterval(40); // 25 Hz
	connect(m_meter_timer, &QTimer::timeout, this, &AudioMixerCard::refresh_meter_levels);
	// UX-22c: no idle 25 Hz timer while the Studio tab is hidden; showEvent starts it.

	refresh_mixer_state();
}

void AudioMixerCard::setup_ui()
{
	setObjectName("PlayTapeAudioMixerCard");
	setStyleSheet(
		"#PlayTapeAudioMixerCard {"
		"  background-color: #171C27;"
		"  border: 1px solid #2B3545;"
		"  border-radius: 12px;"
		"}"
		"QLabel { color: #B0BACC; font-size: 11px; }"
		"QSlider::groove:horizontal {"
		"  height: 4px;"
		"  background: #2B3545;"
		"  border-radius: 2px;"
		"}"
		"QSlider::sub-page:horizontal {"
		"  background: #8178FF;"
		"  border-radius: 2px;"
		"}"
		"QSlider::handle:horizontal {"
		"  background: #FFFFFF;"
		"  width: 12px;"
		"  margin-top: -4px;"
		"  margin-bottom: -4px;"
		"  border-radius: 6px;"
		"}"
	);

	auto *root_layout = new QVBoxLayout(this);
	root_layout->setContentsMargins(12, 6, 12, 6);
	root_layout->setSpacing(4);

	// =============================================================
	// TOP HEADER BAR (Always visible, contains collapse toggle)
	// =============================================================
	m_header_container = new QWidget(this);
	auto *header_layout = new QHBoxLayout(m_header_container);
	header_layout->setContentsMargins(0, 0, 0, 0);
	header_layout->setSpacing(10);

	m_header_title_lbl = new QLabel(tr_text("PlayTape.Mixer.Header", "<b>MIKSER AUDIO</b>"), m_header_container);
	m_header_title_lbl->setStyleSheet("font-size: 11px; font-weight: 700; color: #94a3b8; letter-spacing: 0.5px;");
	header_layout->addWidget(m_header_title_lbl);

	// Collapsed Summary (visible when collapsed)
	m_collapsed_summary = new QWidget(m_header_container);
	auto *summary_layout = new QHBoxLayout(m_collapsed_summary);
	summary_layout->setContentsMargins(0, 0, 0, 0);
	summary_layout->setSpacing(8);

	m_summary_game_lbl = new QLabel(tr_text("PlayTape.Mixer.GameShort100", "Gra: 100%"), m_collapsed_summary);
	m_summary_game_lbl->setStyleSheet("background-color: #064e3b; color: #34d399; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	summary_layout->addWidget(m_summary_game_lbl);

	m_summary_mic_lbl = new QLabel(tr_text("PlayTape.Mixer.MicOffShort", "Mic: Wył"), m_collapsed_summary);
	m_summary_mic_lbl->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	summary_layout->addWidget(m_summary_mic_lbl);

	m_summary_sys_lbl = new QLabel(tr_text("PlayTape.Mixer.SysOffShort", "Sys: Wył"), m_collapsed_summary);
	m_summary_sys_lbl->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	summary_layout->addWidget(m_summary_sys_lbl);

	m_collapsed_summary->setVisible(false); // starts expanded
	header_layout->addWidget(m_collapsed_summary);

	header_layout->addStretch(1);

	m_collapse_btn = new QPushButton(tr_text("PlayTape.Mixer.Collapse", "Zwiń mikser"), m_header_container);
	m_collapse_btn->setIcon(IconHelper::chevron_up_icon(12, QColor("#94a3b8")));
	m_collapse_btn->setFixedHeight(22);
	m_collapse_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; font-size: 10px; padding: 0 8px; font-weight: 600;");
	m_collapse_btn->setCursor(Qt::PointingHandCursor);
	connect(m_collapse_btn, &QPushButton::clicked, this, &AudioMixerCard::toggle_collapsed);
	header_layout->addWidget(m_collapse_btn);

	root_layout->addWidget(m_header_container);

	// =============================================================
	// CHANNELS CONTAINER (3 fader columns)
	// =============================================================
	m_channels_container = new QWidget(this);
	m_channels_container->setObjectName("PlayTapeMixerChannels");
	auto *channels_layout = new QHBoxLayout(m_channels_container);
	channels_layout->setContentsMargins(0, 4, 0, 4);
	channels_layout->setSpacing(12);

	// -------------------------------------------------------------
	// 1. GAME AUDIO STRIP
	// -------------------------------------------------------------
	auto *game_col = new QVBoxLayout();
	game_col->setSpacing(4);

	auto *game_header = new QHBoxLayout();
	m_game_title_lbl = new QLabel(tr_text("PlayTape.Mixer.GameTitle", "<b>Gra</b>"), m_channels_container);
	m_game_title_lbl->setObjectName("PlayTapeMixerGameTitle");
	m_game_status_pill = new QLabel(tr_text("PlayTape.Mixer.Active", "Aktywne"), m_channels_container);
	m_game_status_pill->setObjectName("PlayTapeMixerGameStatus");
	m_game_status_pill->setStyleSheet("background-color: #064e3b; color: #34d399; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	game_header->addWidget(m_game_title_lbl);
	game_header->addWidget(m_game_status_pill);
	game_header->addStretch(1);

	m_game_mute_btn = new QPushButton(m_channels_container);
	m_game_mute_btn->setIcon(IconHelper::volume_icon(false, 14, QColor("#cbd5e1")));
	m_game_mute_btn->setFixedSize(26, 22);
	m_game_mute_btn->setToolTip(tr_text("PlayTape.Mixer.GameMuteTip", "Wycisz / włącz dźwięk gry"));
	m_game_mute_btn->setAccessibleName(tr_text("PlayTape.Mixer.GameMuteTip", "Wycisz / włącz dźwięk gry"));
	m_game_mute_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; padding: 0;");
	connect(m_game_mute_btn, &QPushButton::clicked, this, &AudioMixerCard::on_game_mute_clicked);
	game_header->addWidget(m_game_mute_btn);
	game_col->addLayout(game_header);

	m_game_meter = new AudioMeterWidget(m_channels_container);
	game_col->addWidget(m_game_meter);

	auto *game_vol_row = new QHBoxLayout();
	m_game_vol_slider = new QSlider(Qt::Horizontal, m_channels_container);
	m_game_vol_slider->setMinimumWidth(40);
	m_game_vol_slider->setRange(0, 200);
	m_game_vol_slider->setValue(100);
	connect(m_game_vol_slider, &QSlider::valueChanged, this, &AudioMixerCard::on_game_vol_changed);
	game_vol_row->addWidget(m_game_vol_slider, 1);

	m_game_vol_lbl = new QLabel("100% • 0.0 dB", m_channels_container);
	m_game_vol_lbl->setObjectName("PlayTapeMixerGameVolume");
	m_game_vol_lbl->setFixedWidth(60);
	m_game_vol_lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	m_game_vol_lbl->setStyleSheet("font-size: 10px; color: #94a3b8; font-family: monospace;");
	game_vol_row->addWidget(m_game_vol_lbl);
	game_col->addLayout(game_vol_row);

	channels_layout->addLayout(game_col, 1);

	// Divider
	auto *div1 = new QFrame(m_channels_container);
	div1->setFrameShape(QFrame::VLine);
	div1->setStyleSheet("color: #232834;");
	channels_layout->addWidget(div1);

	// -------------------------------------------------------------
	// 2. MICROPHONE STRIP
	// -------------------------------------------------------------
	auto *mic_col = new QVBoxLayout();
	mic_col->setSpacing(4);

	auto *mic_header = new QHBoxLayout();
	m_mic_title_lbl = new QLabel(tr_text("PlayTape.Mixer.MicTitle", "<b>Mikrofon</b>"), m_channels_container);
	m_mic_title_lbl->setObjectName("PlayTapeMixerMicTitle");
	m_mic_status_pill = new QLabel(tr_text("PlayTape.Mixer.OffShort", "Wył."), m_channels_container);
	m_mic_status_pill->setObjectName("PlayTapeMixerMicStatus");
	m_mic_status_pill->setStyleSheet("background-color: #451a03; color: #fbbf24; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	mic_header->addWidget(m_mic_title_lbl);
	mic_header->addWidget(m_mic_status_pill);
	mic_header->addStretch(1);

	m_mic_filters_btn = new QPushButton(m_channels_container);
	m_mic_filters_btn->setIcon(IconHelper::filters_icon(13, QColor("#cbd5e1")));
	m_mic_filters_btn->setFixedSize(26, 22);
	m_mic_filters_btn->setToolTip(tr_text("PlayTape.Mixer.VoiceFiltersTip", "Filtry mikrofonu i preset Czysty Głos"));
	m_mic_filters_btn->setAccessibleName(
		tr_text("PlayTape.Mixer.VoiceFiltersTip", "Filtry mikrofonu i preset Czysty Głos"));
	m_mic_filters_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; padding: 0;");
	connect(m_mic_filters_btn, &QPushButton::clicked, this, &AudioMixerCard::on_mic_filters_clicked);
	mic_header->addWidget(m_mic_filters_btn);

	m_mic_mute_btn = new QPushButton(m_channels_container);
	m_mic_mute_btn->setIcon(IconHelper::mic_icon(true, 13, QColor("#cbd5e1")));
	m_mic_mute_btn->setFixedSize(26, 22);
	m_mic_mute_btn->setToolTip(tr_text("PlayTape.Mixer.MicMuteTip", "Włącz lub wycisz mikrofon"));
	m_mic_mute_btn->setAccessibleName(tr_text("PlayTape.Mixer.MicMuteTip", "Włącz lub wycisz mikrofon"));
	m_mic_mute_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; padding: 0; font-weight: 600;");
	connect(m_mic_mute_btn, &QPushButton::clicked, this, &AudioMixerCard::on_mic_mute_clicked);
	mic_header->addWidget(m_mic_mute_btn);
	mic_col->addLayout(mic_header);

	m_mic_meter = new AudioMeterWidget(m_channels_container);
	mic_col->addWidget(m_mic_meter);

	auto *mic_vol_row = new QHBoxLayout();
	m_mic_vol_slider = new QSlider(Qt::Horizontal, m_channels_container);
	m_mic_vol_slider->setMinimumWidth(40);
	m_mic_vol_slider->setRange(0, 200);
	m_mic_vol_slider->setValue(100);
	connect(m_mic_vol_slider, &QSlider::valueChanged, this, &AudioMixerCard::on_mic_vol_changed);
	mic_vol_row->addWidget(m_mic_vol_slider, 1);

	m_mic_vol_lbl = new QLabel("100% • 0.0 dB", m_channels_container);
	m_mic_vol_lbl->setObjectName("PlayTapeMixerMicVolume");
	m_mic_vol_lbl->setFixedWidth(60);
	m_mic_vol_lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	m_mic_vol_lbl->setStyleSheet("font-size: 10px; color: #94a3b8; font-family: monospace;");
	mic_vol_row->addWidget(m_mic_vol_lbl);
	mic_col->addLayout(mic_vol_row);

	channels_layout->addLayout(mic_col, 1);

	// Divider
	auto *div2 = new QFrame(m_channels_container);
	div2->setFrameShape(QFrame::VLine);
	div2->setStyleSheet("color: #232834;");
	channels_layout->addWidget(div2);

	// -------------------------------------------------------------
	// 3. SYSTEM AUDIO STRIP
	// -------------------------------------------------------------
	auto *sys_col = new QVBoxLayout();
	sys_col->setSpacing(4);

	auto *sys_header = new QHBoxLayout();
	m_system_title_lbl = new QLabel(tr_text("PlayTape.Mixer.SystemTitle", "<b>System</b>"), m_channels_container);
	m_system_title_lbl->setObjectName("PlayTapeMixerSystemTitle");
	m_system_status_pill = new QLabel(tr_text("PlayTape.Mixer.OffPrivacy", "Wyłączony (prywatność)"), m_channels_container);
	m_system_status_pill->setObjectName("PlayTapeMixerSystemStatus");
	m_system_status_pill->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	sys_header->addWidget(m_system_title_lbl);
	sys_header->addWidget(m_system_status_pill);
	sys_header->addStretch(1);

	m_system_mute_btn = new QPushButton(m_channels_container);
	m_system_mute_btn->setIcon(IconHelper::volume_icon(true, 13, QColor("#cbd5e1")));
	m_system_mute_btn->setFixedSize(26, 22);
	m_system_mute_btn->setToolTip(tr_text("PlayTape.Mixer.SystemMuteTip", "Przełącz nagrywanie dźwięków systemu/pulpitu"));
	m_system_mute_btn->setAccessibleName(
		tr_text("PlayTape.Mixer.SystemMuteTip", "Przełącz nagrywanie dźwięków systemu/pulpitu"));
	m_system_mute_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; padding: 0; font-weight: 600;");
	connect(m_system_mute_btn, &QPushButton::clicked, this, &AudioMixerCard::on_system_mute_clicked);
	sys_header->addWidget(m_system_mute_btn);
	sys_col->addLayout(sys_header);

	m_system_meter = new AudioMeterWidget(m_channels_container);
	sys_col->addWidget(m_system_meter);

	auto *sys_vol_row = new QHBoxLayout();
	m_system_vol_slider = new QSlider(Qt::Horizontal, m_channels_container);
	m_system_vol_slider->setMinimumWidth(40);
	m_system_vol_slider->setRange(0, 200);
	m_system_vol_slider->setValue(100);
	connect(m_system_vol_slider, &QSlider::valueChanged, this, &AudioMixerCard::on_system_vol_changed);
	sys_vol_row->addWidget(m_system_vol_slider, 1);

	m_system_vol_lbl = new QLabel("100% • 0.0 dB", m_channels_container);
	m_system_vol_lbl->setObjectName("PlayTapeMixerSystemVolume");
	m_system_vol_lbl->setFixedWidth(60);
	m_system_vol_lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	m_system_vol_lbl->setStyleSheet("font-size: 10px; color: #94a3b8; font-family: monospace;");
	sys_vol_row->addWidget(m_system_vol_lbl);
	sys_col->addLayout(sys_vol_row);

	channels_layout->addLayout(sys_col, 1);

	root_layout->addWidget(m_channels_container);

	// =============================================================
	// BOTTOM STATUS & QUICK LINKS
	// =============================================================
	m_bottom_container = new QWidget(this);
	m_bottom_container->setObjectName("PlayTapeMixerBottom");
	auto *bottom_row = new QHBoxLayout(m_bottom_container);
	bottom_row->setContentsMargins(0, 2, 0, 0);

	m_track_mode_lbl = new QLabel(tr_text("PlayTape.Mixer.TrackStandard", "Ścieżka: <b>Standardowy Miks Stereo AAC 48 kHz</b> (Track 1)"), m_bottom_container);
	m_track_mode_lbl->setStyleSheet("color: #64748b; font-size: 10px;");
	m_track_mode_lbl->setWordWrap(true);
	m_track_mode_lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_track_mode_lbl->setToolTip(m_track_mode_lbl->text());
	bottom_row->addWidget(m_track_mode_lbl);

	bottom_row->addStretch(1);

	m_advanced_settings_btn = new QPushButton(tr_text("PlayTape.Mixer.DeviceSettings", "Ustawienia"), m_bottom_container);
	m_advanced_settings_btn->setIcon(IconHelper::settings_icon(12, QColor("#8178FF")));
	m_advanced_settings_btn->setToolTip(
		tr_text("PlayTape.Mixer.DeviceSettingsTip", "Ustawienia urządzeń i skrótów..."));
	m_advanced_settings_btn->setAccessibleName(
		tr_text("PlayTape.Mixer.DeviceSettingsTip", "Ustawienia urządzeń i skrótów..."));
	m_advanced_settings_btn->setStyleSheet("background: transparent; border: none; color: #8178FF; font-size: 10px; font-weight: 600; text-decoration: underline;");
	m_advanced_settings_btn->setCursor(Qt::PointingHandCursor);
	connect(m_advanced_settings_btn, &QPushButton::clicked, this, &AudioMixerCard::open_audio_settings_requested);
	bottom_row->addWidget(m_advanced_settings_btn);

	root_layout->addWidget(m_bottom_container);
}

void AudioMixerCard::toggle_collapsed()
{
	set_collapsed(!m_collapsed);
}

void AudioMixerCard::set_meter_updates_enabled(bool enabled)
{
	if (!m_meter_timer) {
		return;
	}
	const bool should_run = enabled && isVisible() && !m_collapsed;
	if (should_run && !m_meter_timer->isActive()) {
		m_meter_timer->start(40);
	} else if (!should_run && m_meter_timer->isActive()) {
		m_meter_timer->stop();
		if (m_game_meter) m_game_meter->reset_levels();
		if (m_mic_meter) m_mic_meter->reset_levels();
		if (m_system_meter) m_system_meter->reset_levels();
	}
}

bool AudioMixerCard::meter_updates_active() const
{
	return m_meter_timer && m_meter_timer->isActive();
}

void AudioMixerCard::showEvent(QShowEvent *event)
{
	QFrame::showEvent(event);
	// UX-22c: meters refresh only while the mixer is actually on screen.
	if (!m_collapsed) {
		m_meter_timer->start(40);
	}
}

void AudioMixerCard::hideEvent(QHideEvent *event)
{
	set_meter_updates_enabled(false);
	QFrame::hideEvent(event);
}

void AudioMixerCard::set_collapsed(bool collapsed)
{
	if (m_collapsed == collapsed) return;
	m_collapsed = collapsed;

	m_channels_container->setVisible(!m_collapsed);
	m_bottom_container->setVisible(!m_collapsed);
	m_collapsed_summary->setVisible(m_collapsed);

	if (m_collapsed) {
		m_collapse_btn->setText(tr_text("PlayTape.Mixer.Expand", "Rozwiń mikser"));
		m_collapse_btn->setIcon(IconHelper::chevron_down_icon(12, QColor("#94a3b8")));
		setFixedHeight(40);
	} else {
		m_collapse_btn->setText(tr_text("PlayTape.Mixer.Collapse", "Zwiń mikser"));
		m_collapse_btn->setIcon(IconHelper::chevron_up_icon(12, QColor("#94a3b8")));
		setMinimumHeight(0);
		setMaximumHeight(QWIDGETSIZE_MAX);
		adjustSize();
	}

	// A collapsed mixer has no visible faders, so it must not poll levels.
	set_meter_updates_enabled(!m_collapsed);
	emit collapsed_changed(m_collapsed);
}

void AudioMixerCard::refresh_mixer_state()
{
	auto &audio = core::AudioManager::instance();

	// 1. Game Audio State
	float g_vol = audio.get_game_audio_volume();
	bool g_muted = audio.is_game_audio_muted();
	m_game_vol_slider->blockSignals(true);
	m_game_vol_slider->setValue(static_cast<int>(std::round(g_vol * 100.0f)));
	m_game_vol_slider->blockSignals(false);
	set_volume_label(m_game_vol_lbl, g_vol);
	m_game_vol_lbl->setStyleSheet(g_vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                             : "font-size: 10px; color: #94a3b8; font-family: monospace;");

	int g_pct = static_cast<int>(std::round(g_vol * 100.0f));
	if (g_muted) {
		m_game_mute_btn->setIcon(IconHelper::volume_icon(true, 13, QColor("#f87171")));
		m_game_status_pill->setText(tr_text("PlayTape.Mixer.Muted", "Wyciszony"));
		m_game_status_pill->setToolTip(tr_text("PlayTape.Mixer.Muted", "Wyciszony"));
		m_game_status_pill->setStyleSheet("background-color: #451a03; color: #fbbf24; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_game_lbl->setText(tr_text("PlayTape.Mixer.GameMutedShort", "Gra: Wyciszony"));
		m_summary_game_lbl->setStyleSheet("background-color: #451a03; color: #fbbf24; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	} else {
		m_game_mute_btn->setIcon(IconHelper::volume_icon(false, 13, QColor("#cbd5e1")));
		std::string status = audio.get_game_audio_status_text();
		const QString full_status = QString::fromStdString(status);
		m_game_status_pill->setToolTip(
			QString(tr_text("PlayTape.Mixer.StatusFullTip", "Pełny stan: %1")).arg(full_status));
		if (status.rfind("Aktywne", 0) == 0) {
			m_game_status_pill->setText(tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"));
			m_game_status_pill->setStyleSheet("background-color: #064e3b; color: #34d399; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
			m_summary_game_lbl->setText(QString(tr_text("PlayTape.Mixer.GameShortPct", "Gra: %1%%2")).arg(g_pct).arg(g_pct > 100 ? " (Boost)" : ""));
			m_summary_game_lbl->setStyleSheet(g_pct > 100 ? "background-color: #451a03; color: #fbbf24; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;"
			                                              : "background-color: #064e3b; color: #34d399; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		} else {
			m_game_status_pill->setText(tr_text("PlayTape.Mixer.WaitingShort", "Czeka"));
			m_game_status_pill->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
			m_summary_game_lbl->setText(QString(tr_text("PlayTape.Mixer.GameShortIdle", "Gra: %1% (Czuwanie)")).arg(g_pct));
			m_summary_game_lbl->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		}
	}

	// 2. Microphone State
	bool mic_on = audio.is_mic_enabled();
	bool mic_conn = audio.is_mic_device_connected();
	float mic_vol = audio.get_mic_volume();
	m_mic_vol_slider->blockSignals(true);
	m_mic_vol_slider->setValue(static_cast<int>(std::round(mic_vol * 100.0f)));
	m_mic_vol_slider->blockSignals(false);
	set_volume_label(m_mic_vol_lbl, mic_vol);
	m_mic_vol_lbl->setStyleSheet(mic_vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                               : "font-size: 10px; color: #94a3b8; font-family: monospace;");

	int m_pct = static_cast<int>(std::round(mic_vol * 100.0f));
	if (!mic_conn) {
		m_mic_mute_btn->setIcon(IconHelper::mic_icon(true, 13, QColor("#f87171")));
		m_mic_mute_btn->setStyleSheet("background-color: #450a0a; border: 1px solid #7f1d1d; border-radius: 4px; color: #f87171; font-size: 10px; padding: 0 6px;");
		m_mic_status_pill->setText(tr_text("PlayTape.Mixer.DisconnectedShort", "Brak"));
		m_mic_status_pill->setToolTip(tr_text("PlayTape.Mixer.Disconnected", "Odłączony"));
		m_mic_status_pill->setStyleSheet("background-color: #450a0a; color: #f87171; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_mic_lbl->setText(tr_text("PlayTape.Mixer.MicNoneShort", "Mic: Brak"));
		m_summary_mic_lbl->setStyleSheet("background-color: #450a0a; color: #f87171; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	} else if (mic_on) {
		m_mic_mute_btn->setIcon(IconHelper::mic_icon(false, 13, QColor("#34d399")));
		m_mic_mute_btn->setStyleSheet("background-color: #064e3b; border: 1px solid #047857; border-radius: 4px; color: #34d399; font-size: 10px; padding: 0 6px; font-weight: 600;");
		m_mic_status_pill->setText(tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"));
		m_mic_status_pill->setToolTip(tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"));
		m_mic_status_pill->setStyleSheet("background-color: #064e3b; color: #34d399; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_mic_lbl->setText(QString("Mic: %1%%2").arg(m_pct).arg(m_pct > 100 ? " (Boost)" : ""));
		m_summary_mic_lbl->setStyleSheet(m_pct > 100 ? "background-color: #451a03; color: #fbbf24; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;"
		                                             : "background-color: #064e3b; color: #34d399; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	} else {
		m_mic_mute_btn->setIcon(IconHelper::mic_icon(true, 13, QColor("#cbd5e1")));
		m_mic_mute_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; font-size: 10px; padding: 0 6px;");
		m_mic_status_pill->setText(tr_text("PlayTape.Mixer.OffShort", "Wył."));
		m_mic_status_pill->setToolTip(tr_text("PlayTape.Mixer.Off", "Wyłączony"));
		m_mic_status_pill->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_mic_lbl->setText(tr_text("PlayTape.Mixer.MicOffShort", "Mic: Wył"));
		m_summary_mic_lbl->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	}

	// 3. System Audio State
	bool sys_on = audio.is_system_audio_enabled();
	float sys_vol = audio.get_system_audio_volume();
	m_system_vol_slider->blockSignals(true);
	m_system_vol_slider->setValue(static_cast<int>(std::round(sys_vol * 100.0f)));
	m_system_vol_slider->blockSignals(false);
	set_volume_label(m_system_vol_lbl, sys_vol);
	m_system_vol_lbl->setStyleSheet(sys_vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                                 : "font-size: 10px; color: #94a3b8; font-family: monospace;");

	int s_pct = static_cast<int>(std::round(sys_vol * 100.0f));
	if (sys_on) {
		m_system_mute_btn->setIcon(IconHelper::volume_icon(false, 13, QColor("#34d399")));
		m_system_mute_btn->setStyleSheet("background-color: #064e3b; border: 1px solid #047857; border-radius: 4px; color: #34d399; font-size: 10px; padding: 0 6px; font-weight: 600;");
		m_system_status_pill->setText(tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"));
		m_system_status_pill->setToolTip(tr_text("PlayTape.Mixer.ActiveMasc", "Aktywny"));
		m_system_status_pill->setStyleSheet("background-color: #064e3b; color: #34d399; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_sys_lbl->setText(QString("Sys: %1%%2").arg(s_pct).arg(s_pct > 100 ? " (Boost)" : ""));
		m_summary_sys_lbl->setStyleSheet(s_pct > 100 ? "background-color: #451a03; color: #fbbf24; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;"
		                                             : "background-color: #064e3b; color: #34d399; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	} else {
		m_system_mute_btn->setIcon(IconHelper::volume_icon(true, 13, QColor("#cbd5e1")));
		m_system_mute_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; color: #cbd5e1; font-size: 10px; padding: 0 6px;");
		m_system_status_pill->setText(tr_text("PlayTape.Mixer.OffShort", "Wył."));
		m_system_status_pill->setToolTip(tr_text("PlayTape.Mixer.OffPrivacy", "Wyłączony (prywatność)"));
		m_system_status_pill->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 1px 6px; border-radius: 4px; font-weight: 600; font-size: 10px;");
		m_summary_sys_lbl->setText(tr_text("PlayTape.Mixer.SysOffShort", "Sys: Wył"));
		m_summary_sys_lbl->setStyleSheet("background-color: #1e293b; color: #94a3b8; padding: 2px 8px; border-radius: 4px; font-weight: 600; font-size: 10px;");
	}

	// 4. Track Mode text
	if (audio.get_audio_track_mode() == core::AudioTrackMode::MultiTrack) {
		m_track_mode_lbl->setText(tr_text("PlayTape.Mixer.TrackMulti", "Ścieżki: <b>Wielościeżkowy (Track 1 Miks • Track 2 Gra • Track 3 Mic)</b>"));
	} else {
		m_track_mode_lbl->setText(tr_text("PlayTape.Mixer.TrackStandard", "Ścieżka: <b>Standardowy Miks Stereo AAC 48 kHz</b> (Track 1)"));
	}
	m_track_mode_lbl->setToolTip(m_track_mode_lbl->text());
}

void AudioMixerCard::refresh_meter_levels()
{
	if (!isVisible() || !m_channels_container || !m_channels_container->isVisible()) {
		return;
	}

	auto &audio = core::AudioManager::instance();
	auto game_lvl = audio.get_game_audio_levels();
	auto mic_lvl = audio.get_mic_levels();
	auto sys_lvl = audio.get_system_audio_levels();

	if (audio.is_game_audio_muted()) {
		m_game_meter->reset_levels();
	} else {
		m_game_meter->set_levels(game_lvl.magnitude, game_lvl.peak, game_lvl.clipping);
	}

	if (!audio.is_mic_enabled() || audio.is_mic_muted()) {
		m_mic_meter->reset_levels();
	} else {
		m_mic_meter->set_levels(mic_lvl.magnitude, mic_lvl.peak, mic_lvl.clipping);
	}

	if (!audio.is_system_audio_enabled() || audio.is_system_audio_muted()) {
		m_system_meter->reset_levels();
	} else {
		m_system_meter->set_levels(sys_lvl.magnitude, sys_lvl.peak, sys_lvl.clipping);
	}
}

void AudioMixerCard::on_game_vol_changed(int value)
{
	float vol = value / 100.0f;
	core::AudioManager::instance().set_game_audio_volume(vol);
	set_volume_label(m_game_vol_lbl, vol);
	m_game_vol_lbl->setStyleSheet(vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                           : "font-size: 10px; color: #94a3b8; font-family: monospace;");
}

void AudioMixerCard::on_game_mute_clicked()
{
	auto &audio = core::AudioManager::instance();
	bool muted = !audio.is_game_audio_muted();
	audio.set_game_audio_muted(muted);
	refresh_mixer_state();
}

void AudioMixerCard::on_mic_vol_changed(int value)
{
	float vol = value / 100.0f;
	core::AudioManager::instance().set_mic_volume(vol);
	set_volume_label(m_mic_vol_lbl, vol);
	m_mic_vol_lbl->setStyleSheet(vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                          : "font-size: 10px; color: #94a3b8; font-family: monospace;");
}

void AudioMixerCard::on_mic_mute_clicked()
{
	auto &audio = core::AudioManager::instance();
	bool enable = !audio.is_mic_enabled();
	audio.set_mic_enabled(enable);
	refresh_mixer_state();
}

void AudioMixerCard::on_mic_filters_clicked()
{
	auto &audio = core::AudioManager::instance();

	QDialog dlg(this);
	dlg.setWindowTitle(tr_text("PlayTape.Mixer.FiltersTitle", "Filtry mikrofonu — PlayTape"));
	dlg.setStyleSheet("background-color: #13161c; color: #cbd5e1;");
	dlg.setMinimumWidth(340);

	auto *layout = new QVBoxLayout(&dlg);
	layout->setContentsMargins(16, 16, 16, 16);
	layout->setSpacing(12);

	auto *preset_box = new QCheckBox(tr_text("PlayTape.Mixer.CleanVoicePreset", "<b>Preset „Czysty Głos” (Zalecane)</b>"), &dlg);
	preset_box->setChecked(audio.is_voice_preset_enabled());
	preset_box->setStyleSheet("font-size: 12px; color: #8178FF;");
	layout->addWidget(preset_box);

	auto *info = new QLabel(tr_text("PlayTape.Mixer.CleanVoiceInfo", "Automatycznie aktywuje filtr redukcji szumów (RNNoise), kompresor głosu oraz limiter przesterowań."), &dlg);
	info->setWordWrap(true);
	info->setStyleSheet("color: #94a3b8; font-size: 11px;");
	layout->addWidget(info);

	auto *div = new QFrame(&dlg);
	div->setFrameShape(QFrame::HLine);
	div->setStyleSheet("color: #232834;");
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
	close_btn->setStyleSheet("background-color: #1e2430; border: 1px solid #2d3545; border-radius: 4px; padding: 6px; font-weight: 600; color: #ffffff;");
	connect(close_btn, &QPushButton::clicked, &dlg, &QDialog::accept);
	layout->addWidget(close_btn);

	dlg.exec();
}

void AudioMixerCard::on_system_vol_changed(int value)
{
	float vol = value / 100.0f;
	core::AudioManager::instance().set_system_audio_volume(vol);
	set_volume_label(m_system_vol_lbl, vol);
	m_system_vol_lbl->setStyleSheet(vol > 1.001f ? "font-size: 10px; color: #fbbf24; font-weight: 700; font-family: monospace;"
	                                             : "font-size: 10px; color: #94a3b8; font-family: monospace;");
}

void AudioMixerCard::on_system_mute_clicked()
{
	auto &audio = core::AudioManager::instance();
	bool enable = !audio.is_system_audio_enabled();
	audio.set_system_audio_enabled(enable);
	refresh_mixer_state();
}

} // namespace playtape::frontend
