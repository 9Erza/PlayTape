#pragma once

// A-01a: "Dźwięk, mikrofon i miksowanie" settings page, extracted from PlayTapeWorkspace.

#include <QFrame>

class QCheckBox;
class QComboBox;
class QLabel;
class QSlider;
class QSpinBox;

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
	void on_game_volume_changed(int value);
	void on_mic_volume_changed(int value);
	void on_system_volume_changed(int value);
	void on_game_mute_toggled(bool muted);
	void on_mic_mute_toggled(bool muted);
	void on_system_mute_toggled(bool muted);

private:
	QComboBox *m_mic_device_combo = nullptr;
	QComboBox *m_mic_hotkey_combo = nullptr;
	QComboBox *m_audio_track_combo = nullptr;
	QCheckBox *m_system_audio_box = nullptr;
	QCheckBox *m_voice_preset_box = nullptr;
	QLabel *m_double_audio_warning = nullptr;
	QLabel *m_game_status_label = nullptr;
	QSlider *m_game_volume_slider = nullptr;
	QSpinBox *m_game_volume_spin = nullptr;
	QCheckBox *m_game_mute_box = nullptr;
	QSlider *m_mic_volume_slider = nullptr;
	QSpinBox *m_mic_volume_spin = nullptr;
	QCheckBox *m_mic_mute_box = nullptr;
	QSlider *m_system_volume_slider = nullptr;
	QSpinBox *m_system_volume_spin = nullptr;
	QCheckBox *m_system_mute_box = nullptr;
};

} // namespace playtape::frontend
