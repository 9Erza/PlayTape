#pragma once

// UX-12: small "clip saved" toast in the top-right corner of the monitor with the game.
// Never takes focus and ignores the mouse, so it cannot interrupt the game. In exclusive
// fullscreen games Windows does not show it; the confirmation sound (UX-01) covers that case.

#include <QString>
#include <QWidget>

class QLabel;
class QPropertyAnimation;
class QScreen;
class QTimer;

namespace playtape::frontend {

class OverlayToast : public QWidget {
	Q_OBJECT

public:
	static void show_message(const QString &text, QScreen *screen = nullptr);
	// The toast window, or nullptr before the first message (used by --ui-tour screenshots).
	static QWidget *current();

private:
	explicit OverlayToast();
	void present(const QString &text, QScreen *screen);
	void place_on_screen(QScreen *screen);

	QLabel *m_label = nullptr;
	QTimer *m_hide_timer = nullptr;
	QPropertyAnimation *m_fade = nullptr;
};

} // namespace playtape::frontend
