#pragma once

// APP-04: the mixer's right column: tracks in the recording, clean voice and the microphone hotkey.

#include <QFrame>

#include <array>

class QLabel;
class QRadioButton;
class QPushButton;
class QVBoxLayout;

namespace playtape::frontend {

class Keycaps;
class ToggleSwitch;

class MixerSidePanel final : public QFrame {
	Q_OBJECT

public:
	explicit MixerSidePanel(QWidget *parent = nullptr);

	void refresh(); // from AudioManager and the configured hotkeys

private:
	void build_tracks(QVBoxLayout *column);
	void build_clean_voice(QVBoxLayout *column);
	void build_hotkey(QVBoxLayout *column);
	void refresh_hotkey();

	QRadioButton *m_stereo = nullptr;
	QRadioButton *m_multi = nullptr;
	ToggleSwitch *m_clean = nullptr;
	std::array<QLabel *, 3> m_filters{};
	std::array<QPushButton *, 4> m_modes{}; // indexed by MicHotkeyMode
	QLabel *m_hotkey_hint = nullptr;
	Keycaps *m_keys = nullptr;
};

} // namespace playtape::frontend
