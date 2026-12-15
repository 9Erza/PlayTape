#pragma once

#include <QFrame>

class QBoxLayout;
class QComboBox;
class QLabel;
class QTimer;
class QVBoxLayout;

namespace playtape::frontend {

class MixerChannelStrip;
class MixerSidePanel;

// The mixer page: game, microphone and system channels plus the side panel.
class AudioMixerCard : public QFrame {
	Q_OBJECT

public:
	explicit AudioMixerCard(QWidget *parent = nullptr);
	~AudioMixerCard() override = default;

	bool meter_updates_active() const;

protected:
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

public slots:
	void refresh_mixer_state();
	void refresh_meter_levels();
	void on_mic_filters_clicked();
	void set_meter_updates_enabled(bool enabled);

signals:
	void open_audio_settings_requested();

private:
	void build_header(QVBoxLayout *column);
	void build_strips(QBoxLayout *row);
	void populate_microphones();
	void refresh_game();
	void refresh_mic();
	void refresh_system();

	QBoxLayout *m_body = nullptr;
	MixerChannelStrip *m_game = nullptr;
	MixerChannelStrip *m_mic = nullptr;
	MixerChannelStrip *m_system = nullptr;
	MixerSidePanel *m_side = nullptr;
	QLabel *m_game_device = nullptr;
	QComboBox *m_mic_device = nullptr;

	// 25 Hz update timer for smooth, non-blocking peak metering
	QTimer *m_meter_timer = nullptr;
};

} // namespace playtape::frontend
