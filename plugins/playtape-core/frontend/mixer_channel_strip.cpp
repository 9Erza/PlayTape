#include "mixer_channel_strip.hpp"

#include "audio_meter_widget.hpp"
#include "icon_helper.hpp"
#include "pt_style.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"
#include "../core/audio_manager.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <cmath>

namespace playtape::frontend {

namespace {

int percent(float volume)
{
	return static_cast<int>(std::round(volume * 100.0f));
}

// The tooltip of the fader value: the same level in decibels.
QString decibels(float volume)
{
	if (volume <= 0.0001f) return QStringLiteral("-inf dB");
	const float db = 20.0f * std::log10(volume);
	return (db > 0.05f ? QStringLiteral("+") : QString()) + QString::number(db, 'f', 1) + " dB";
}

const char *tone_class(MixerChannelStrip::Tone tone)
{
	switch (tone) {
	case MixerChannelStrip::Tone::Ok:
		return "ptDot ptDotOk";
	case MixerChannelStrip::Tone::Warn:
		return "ptDot ptDotWarn";
	case MixerChannelStrip::Tone::Error:
		return "ptDot ptDotErr";
	default:
		return "ptDot";
	}
}

} // namespace

MixerChannelStrip::MixerChannelStrip(const QString &key, const QIcon &icon, const QString &title, QWidget *device,
				     QWidget *parent)
	: QFrame(parent),
	  m_key(key)
{
	set_pt_class(this, "ptMixerChannel");
	setMinimumWidth(200);
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(16, 14, 16, 14);
	column->setSpacing(10);

	build_header(column, icon, title);
	column->addWidget(device);
	build_level_area(column);

	m_peak = new QLabel(tr_text("PlayTape.Mixer.NoSignal", "brak sygnału"), this);
	m_peak->setObjectName(object_name("Peak"));
	m_peak->setAlignment(Qt::AlignCenter);
	set_pt_class(m_peak, "ptMixerPeak");
	column->addWidget(m_peak);

	m_buttons = new QHBoxLayout();
	m_buttons->setSpacing(8);
	m_mute = new QPushButton(this);
	set_pt_class(m_mute, "PlayTapeSecondaryBtn");
	connect(m_mute, &QPushButton::clicked, this, &MixerChannelStrip::mute_clicked);
	m_buttons->addWidget(m_mute, 1);
	column->addLayout(m_buttons);
}

QString MixerChannelStrip::object_name(const char *part) const
{
	return "PlayTapeMixer" + m_key + QLatin1String(part);
}

void MixerChannelStrip::build_header(QVBoxLayout *column, const QIcon &icon, const QString &title)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(8);
	auto *image = new QLabel(this);
	image->setPixmap(icon.pixmap(18, 18));
	row->addWidget(image);
	auto *name = new QLabel(title, this);
	name->setObjectName(object_name("Title"));
	set_pt_class(name, "ptMixerName");
	row->addWidget(name);
	row->addStretch(1);
	m_dot = new QLabel(this);
	m_dot->setFixedSize(8, 8);
	set_pt_class(m_dot, "ptDot");
	row->addWidget(m_dot);
	m_status = new QLabel(this);
	m_status->setObjectName(object_name("Status"));
	set_pt_class(m_status, "ptMixerStatus");
	row->addWidget(m_status);
	column->addLayout(row);
}

// The meter and the fader side by side, as tall as the page allows.
void MixerChannelStrip::build_level_area(QVBoxLayout *column)
{
	auto *row = new QHBoxLayout();
	row->setSpacing(28);
	row->addStretch(1);
	m_meter = new AudioMeterWidget(this);
	m_meter->setObjectName(object_name("Meter"));
	row->addWidget(m_meter);

	auto *fader = new QVBoxLayout();
	fader->setSpacing(6);
	m_slider = new QSlider(Qt::Vertical, this);
	m_slider->setRange(0, 200);
	m_slider->setFixedWidth(36);
	m_slider->setValue(100);
	m_slider->setAccessibleName(tr_text("PlayTape.Mixer.VolumeCaption", "Głośność"));
	connect(m_slider, &QSlider::valueChanged, this, [this](int value) {
		show_volume(value / 100.0f);
		emit volume_changed(value / 100.0f);
	});
	fader->addWidget(m_slider, 1, Qt::AlignHCenter);
	m_volume = new QLabel(this);
	m_volume->setObjectName(object_name("Volume"));
	m_volume->setMinimumWidth(44);
	m_volume->setAlignment(Qt::AlignCenter);
	fader->addWidget(m_volume);
	row->addLayout(fader);
	row->addStretch(1);
	column->addLayout(row, 1);
	show_volume(1.0f);
}

void MixerChannelStrip::show_volume(float volume)
{
	m_volume->setText(QString::number(percent(volume)) + "%");
	m_volume->setToolTip(decibels(volume));
	set_pt_class(m_volume, volume > 1.001f ? "ptValue ptValueBoost" : "ptValue");
}

void MixerChannelStrip::set_volume(float volume)
{
	const QSignalBlocker blocker(m_slider);
	m_slider->setValue(percent(volume));
	show_volume(volume);
}

void MixerChannelStrip::set_status(Tone tone, const QString &text, const QString &tooltip)
{
	set_pt_class(m_dot, tone_class(tone));
	m_status->setText(text);
	m_status->setToolTip(tooltip);
}

void MixerChannelStrip::set_recording(bool on, const QString &tooltip)
{
	m_mute->setText(on ? tr_text("PlayTape.Mixer.Mute", "Wycisz") : tr_text("PlayTape.Mixer.Unmute", "Włącz"));
	m_mute->setIcon(IconHelper::volume_icon(!on, 14, theme_color(on ? "@text@" : "@warning@")));
	m_mute->setToolTip(tooltip);
	m_mute->setAccessibleName(tooltip);
}

QPushButton *MixerChannelStrip::add_filters_button()
{
	auto *button = new QPushButton(IconHelper::filters_icon(14, theme_color("@text@")),
				       tr_text("PlayTape.Mixer.Filters", "Filtry"), this);
	set_pt_class(button, "PlayTapeSecondaryBtn");
	m_buttons->addWidget(button, 1);
	return button;
}

void MixerChannelStrip::set_levels(const core::AudioChannelLevels &levels, bool silent)
{
	if (silent) {
		m_meter->reset_levels();
	} else {
		m_meter->set_levels(levels.magnitude, levels.peak, levels.clipping);
	}
	const bool quiet = silent || levels.peak <= -59.9f;
	m_peak->setText(quiet ? tr_text("PlayTape.Mixer.NoSignal", "brak sygnału")
			      : tr_text("PlayTape.Mixer.Peak", "Szczyt %1 dBFS").arg(QString::number(levels.peak, 'f', 0)));
}

void MixerChannelStrip::reset_levels()
{
	m_meter->reset_levels();
}

} // namespace playtape::frontend
