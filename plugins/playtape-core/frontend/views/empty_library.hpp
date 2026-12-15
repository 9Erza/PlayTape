#pragma once

// The Start page before the first clip: what PlayTape does, in three steps on a film strip.

#include <QFrame>

class QHBoxLayout;
class QLabel;

namespace playtape::frontend {

class Keycaps;

class EmptyLibrary final : public QFrame {
	Q_OBJECT

public:
	explicit EmptyLibrary(QWidget *parent = nullptr);

	// The configured save shortcut and buffer length.
	void set_capture(const QString &hotkey, uint32_t buffer_seconds);

signals:
	void change_hotkey_requested();
	void audio_settings_requested();
	void open_folder_requested();

private:
	QWidget *build_strip();
	QHBoxLayout *build_actions();

	Keycaps *m_keys = nullptr;
	QLabel *m_third = nullptr;
};

} // namespace playtape::frontend
