#pragma once

// A-01a: "Dźwięk, mikrofon i miksowanie" settings page, extracted from PlayTapeWorkspace.

#include <QFrame>

class QCheckBox;
class QComboBox;

namespace playtape::frontend {

class AudioSettingsPage : public QFrame {
	Q_OBJECT

public:
	explicit AudioSettingsPage(QWidget *parent = nullptr);

signals:
	void mixer_changed();
	void advanced_filters_requested();

private slots:
	void on_mic_device_changed(int index);
	void on_mic_hotkey_changed(int index);
	void on_audio_track_changed(int index);
	void on_system_audio_toggled(bool checked);
	void on_voice_preset_toggled(bool checked);

private:
	QComboBox *m_mic_device_combo = nullptr;
	QComboBox *m_mic_hotkey_combo = nullptr;
	QComboBox *m_audio_track_combo = nullptr;
	QCheckBox *m_system_audio_box = nullptr;
	QCheckBox *m_voice_preset_box = nullptr;
	QLabel *m_double_audio_warning = nullptr;
};

} // namespace playtape::frontend
