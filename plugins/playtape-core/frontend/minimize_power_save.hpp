#pragma once

// PERF-04: the same power saving as "hidden to tray" while the PlayTape window is only minimized
// (tray disabled or minimize-to-tray off): the 1 Hz status timer, the audio meters and the OBS
// preview stop on Qt::WindowMinimized and come back when the window is restored.
// Driven by WindowStateChange events of the watched window, no polling.

#include <QObject>
#include <QPointer>

#include <functional>

class QTimer;
class QWidget;

namespace playtape::frontend {

class MinimizePowerSave : public QObject {
public:
	struct Actions {
		std::function<void()> suspend; // meters/preview off (main thread)
		std::function<void()> resume;  // meters/preview back (main thread)
	};

	MinimizePowerSave(QTimer *status_timer, Actions actions, QObject *parent = nullptr);

	// Watches `window` (the top-level PlayTape window); a previous window is released.
	void watch(QWidget *window);
	QWidget *watched_window() const { return m_window; }

	// Applies a minimized/restored state; repeated calls with the same state do nothing.
	void set_minimized(bool minimized);
	bool is_suspended() const { return m_suspended; }

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	QPointer<QTimer> m_timer;
	Actions m_actions;
	QPointer<QWidget> m_window;
	bool m_suspended = false;
	bool m_timer_was_active = false;
};

} // namespace playtape::frontend
