#pragma once

// APP-04: one mixer channel: name, state, device, meter, fader and its buttons.

#include <QFrame>
#include <QIcon>

class QHBoxLayout;
class QLabel;
class QPushButton;
class QSlider;
class QVBoxLayout;

namespace playtape::core {
struct AudioChannelLevels;
}

namespace playtape::frontend {

class AudioMeterWidget;

class MixerChannelStrip final : public QFrame {
	Q_OBJECT

public:
	enum class Tone { Idle, Ok, Warn, Error };

	// `key` names the channel's widgets (PlayTapeMixer<key>Title, ...); `device` is what it records.
	MixerChannelStrip(const QString &key, const QIcon &icon, const QString &title, QWidget *device,
			  QWidget *parent = nullptr);

	void set_volume(float volume);
	void set_status(Tone tone, const QString &text, const QString &tooltip);
	void set_recording(bool on, const QString &tooltip); // what the first button offers
	void set_levels(const core::AudioChannelLevels &levels, bool silent);
	void reset_levels();
	QPushButton *add_filters_button();

signals:
	void volume_changed(float volume);
	void mute_clicked();

private:
	void build_header(QVBoxLayout *column, const QIcon &icon, const QString &title);
	void build_level_area(QVBoxLayout *column);
	void show_volume(float volume);
	QString object_name(const char *part) const;

	QString m_key;
	QLabel *m_dot = nullptr;
	QLabel *m_status = nullptr;
	AudioMeterWidget *m_meter = nullptr;
	QSlider *m_slider = nullptr;
	QLabel *m_volume = nullptr;
	QLabel *m_peak = nullptr;
	QHBoxLayout *m_buttons = nullptr;
	QPushButton *m_mute = nullptr;
};

} // namespace playtape::frontend
