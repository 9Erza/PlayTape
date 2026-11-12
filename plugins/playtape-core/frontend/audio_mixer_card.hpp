#pragma once

#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QPointer>

namespace playtape::frontend {

class AudioMeterWidget;

class AudioMixerCard : public QFrame {
	Q_OBJECT

public:
	explicit AudioMixerCard(QWidget *parent = nullptr);
	~AudioMixerCard() override = default;

public slots:
	void refresh_mixer_state();
	void refresh_meter_levels();
	void on_mic_filters_clicked();

signals:
	void open_audio_settings_requested();

private slots:
	// Game Audio
	void on_game_vol_changed(int value);
	void on_game_mute_clicked();

	// Microphone
	void on_mic_vol_changed(int value);
	void on_mic_mute_clicked();

	// System Audio
	void on_system_vol_changed(int value);
	void on_system_mute_clicked();

private:
	void setup_ui();

	// Game Audio Controls
	QLabel *m_game_title_lbl = nullptr;
	QLabel *m_game_status_pill = nullptr;
	QLabel *m_game_vol_lbl = nullptr;
	QSlider *m_game_vol_slider = nullptr;
	QPushButton *m_game_mute_btn = nullptr;
	AudioMeterWidget *m_game_meter = nullptr;

	// Microphone Controls
	QLabel *m_mic_title_lbl = nullptr;
	QLabel *m_mic_status_pill = nullptr;
	QLabel *m_mic_vol_lbl = nullptr;
	QSlider *m_mic_vol_slider = nullptr;
	QPushButton *m_mic_mute_btn = nullptr;
	QPushButton *m_mic_filters_btn = nullptr;
	AudioMeterWidget *m_mic_meter = nullptr;

	// System Audio Controls
	QLabel *m_system_title_lbl = nullptr;
	QLabel *m_system_status_pill = nullptr;
	QLabel *m_system_vol_lbl = nullptr;
	QSlider *m_system_vol_slider = nullptr;
	QPushButton *m_system_mute_btn = nullptr;
	AudioMeterWidget *m_system_meter = nullptr;

	// Bottom Bar
	QLabel *m_track_mode_lbl = nullptr;
	QPushButton *m_advanced_settings_btn = nullptr;

	// 25 Hz update timer for smooth, non-blocking peak metering
	QTimer *m_meter_timer = nullptr;
};

} // namespace playtape::frontend
