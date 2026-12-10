#include "frontend/minimize_power_save.hpp"

#include "../core/logger.hpp"

#include <QEvent>
#include <QTimer>
#include <QWidget>

namespace playtape::frontend {

MinimizePowerSave::MinimizePowerSave(QTimer *status_timer, Actions actions, QObject *parent)
	: QObject(parent),
	  m_timer(status_timer),
	  m_actions(std::move(actions))
{
}

void MinimizePowerSave::watch(QWidget *window)
{
	if (m_window == window) {
		return;
	}
	if (m_window) {
		m_window->removeEventFilter(this);
	}
	m_window = window;
	if (m_window) {
		m_window->installEventFilter(this);
		set_minimized(m_window->isMinimized());
	}
}

void MinimizePowerSave::set_minimized(bool minimized)
{
	if (minimized == m_suspended) {
		return;
	}
	m_suspended = minimized;
	if (minimized) {
		Logger::info("PERF-04: window minimized, pausing the status timer, meters and preview.");
		m_timer_was_active = m_timer && m_timer->isActive();
		if (m_timer) {
			m_timer->stop();
		}
		if (m_actions.suspend) {
			m_actions.suspend();
		}
		return;
	}
	Logger::info("PERF-04: window restored, resuming the status timer, meters and preview.");
	if (m_timer && m_timer_was_active && !m_timer->isActive()) {
		m_timer->start();
	}
	m_timer_was_active = false;
	if (m_actions.resume) {
		m_actions.resume();
	}
}

bool MinimizePowerSave::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_window && event->type() == QEvent::WindowStateChange) {
		set_minimized(m_window->isMinimized());
	}
	return QObject::eventFilter(watched, event);
}

} // namespace playtape::frontend
