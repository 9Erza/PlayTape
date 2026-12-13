#pragma once

#include <QFrame>
#include <QHideEvent>
#include <QLabel>
#include <QPushButton>
#include <QShowEvent>
#include <QSlider>
#include <QVBoxLayout>
#include <QTimer>
#include <QPointer>

namespace playtape::frontend {

class AudioMeterWidget;

class AudioMixerCard : public QFrame {
	Q_OBJECT

public:
	explicit AudioMixerCard(QWidget *parent = nullptr);
	~AudioMixerCard() override = default;

	void set_collapsed(bool collapsed);
	bool meter_updates_active() const;

protected:
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;

public slots:
	void refresh_mixer_state();
	void refresh_meter_levels();
	void on_mic_filters_clicked();
	void toggle_collapsed();
	void set_meter_updates_enabled(bool enabled);

signals:
	void open_audio_settings_requested();
	void collapsed_changed(bool collapsed);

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
	void build_game_channel(QVBoxLayout *channels_layout);
	void build_mic_channel(QVBoxLayout *channels_layout);
	void build_system_channel(QVBoxLayout *channels_layout);

	bool m_collapsed = false;

	// Header & Collapse Controls
	QWidget *m_header_container = nullptr;
	QLabel *m_header_title_lbl = nullptr;
	QWidget *m_collapsed_summary = nullptr;
	QLabel *m_summary_game_lbl = nullptr;
	QLabel *m_summary_mic_lbl = nullptr;
	QLabel *m_summary_sys_lbl = nullptr;
	QPushButton *m_collapse_btn = nullptr;
	QPushButton *m_header_settings_btn = nullptr;

	// Expandable Main Containers
	QWidget *m_channels_container = nullptr;
	QWidget *m_bottom_container = nullptr;

	// Game Audio Controls
	QLabel *m_game_title_lbl = nullptr;
	QLabel *m_game_status_pill = nullptr;
	QLabel *m_game_vol_lbl = nullptr;
	QSlider *m_game_vol_slider = nullptr;
	QPushButton *m_game_mute_btn = nullptr;
	AudioMeterWidget *m_game_meter = nullptr;
	QLabel *m_game_peak_lbl = nullptr;

	// Microphone Controls
	QLabel *m_mic_title_lbl = nullptr;
	QLabel *m_mic_status_pill = nullptr;
	QLabel *m_mic_vol_lbl = nullptr;
	QSlider *m_mic_vol_slider = nullptr;
	QPushButton *m_mic_mute_btn = nullptr;
	QPushButton *m_mic_filters_btn = nullptr;
	AudioMeterWidget *m_mic_meter = nullptr;
	QLabel *m_mic_peak_lbl = nullptr;

	// System Audio Controls
	QLabel *m_system_title_lbl = nullptr;
	QLabel *m_system_status_pill = nullptr;
	QLabel *m_system_vol_lbl = nullptr;
	QSlider *m_system_vol_slider = nullptr;
	QPushButton *m_system_mute_btn = nullptr;
	AudioMeterWidget *m_system_meter = nullptr;
	QLabel *m_system_peak_lbl = nullptr;

	// Bottom Bar
	QLabel *m_track_mode_lbl = nullptr;
	QPushButton *m_advanced_settings_btn = nullptr;

	// 25 Hz update timer for smooth, non-blocking peak metering
	QTimer *m_meter_timer = nullptr;
};

} // namespace playtape::frontend
