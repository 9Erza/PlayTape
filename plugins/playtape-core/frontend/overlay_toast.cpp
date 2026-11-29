#include "frontend/overlay_toast.hpp"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QScreen>
#include <QTimer>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace playtape::frontend {

namespace {
constexpr int kVisibleMs = 2500;
constexpr int kMargin = 24;
} // namespace

OverlayToast::OverlayToast()
	: QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
				   Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput)
{
	setAttribute(Qt::WA_ShowWithoutActivating);
	setAttribute(Qt::WA_TranslucentBackground);
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setFocusPolicy(Qt::NoFocus);
	setObjectName("PlayTapeOverlayToast");

	auto *layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	m_label = new QLabel(this);
	m_label->setObjectName("PlayTapeOverlayToastLabel");
	m_label->setStyleSheet("#PlayTapeOverlayToastLabel { background-color: rgba(18, 21, 30, 235); color: #F5F6FC;"
			       " border: 1px solid #8B7BFF; border-radius: 10px; padding: 10px 16px;"
			       " font-size: 14px; font-weight: 700; }");
	layout->addWidget(m_label);

	m_hide_timer = new QTimer(this);
	m_hide_timer->setSingleShot(true);
	m_fade = new QPropertyAnimation(this, "windowOpacity", this);
	m_fade->setDuration(300);
	connect(m_hide_timer, &QTimer::timeout, this, [this]() {
		m_fade->stop();
		m_fade->setStartValue(1.0);
		m_fade->setEndValue(0.0);
		m_fade->start();
	});
	connect(m_fade, &QPropertyAnimation::finished, this, [this]() {
		if (windowOpacity() < 0.05) {
			hide();
		}
	});
}

namespace {
OverlayToast *s_toast = nullptr; // lives for the whole process (main thread only)
}

QWidget *OverlayToast::current()
{
	return s_toast;
}

void OverlayToast::show_message(const QString &text, QScreen *screen)
{
	if (!s_toast) {
		s_toast = new OverlayToast();
	}
	s_toast->present(text, screen);
}

void OverlayToast::present(const QString &text, QScreen *screen)
{
	m_label->setText(text);
	adjustSize();
	place_on_screen(screen);
	m_fade->stop();
	setWindowOpacity(1.0);
	show();
	raise();
	m_hide_timer->start(kVisibleMs);
}

void OverlayToast::place_on_screen(QScreen *screen)
{
#ifdef _WIN32
	// The game is the foreground window: use its monitor.
	if (HWND fg = screen ? nullptr : GetForegroundWindow()) {
		RECT r{};
		if (GetWindowRect(fg, &r)) {
			const QPoint center((r.left + r.right) / 2, (r.top + r.bottom) / 2);
			for (QScreen *s : QGuiApplication::screens()) {
				// Screen geometry is in device-independent pixels; compare in physical pixels.
				const QRect g = s->geometry();
				const qreal dpr = s->devicePixelRatio();
				const QRect phys(QPoint(int(g.x() * dpr), int(g.y() * dpr)), QSize(int(g.width() * dpr), int(g.height() * dpr)));
				if (phys.contains(center)) {
					screen = s;
					break;
				}
			}
		}
	}
#endif
	if (!screen) {
		screen = QGuiApplication::primaryScreen();
	}
	if (!screen) {
		return;
	}
	const QRect area = screen->geometry();
	move(area.right() - width() - kMargin, area.top() + kMargin);
}

} // namespace playtape::frontend
