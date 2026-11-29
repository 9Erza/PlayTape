#include "window_caption_buttons.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QToolButton>

namespace playtape::frontend {

namespace {

QToolButton *make_button(const QString &object_name, const QIcon &icon, const QString &text, QWidget *parent)
{
	auto *button = new QToolButton(parent);
	button->setObjectName(object_name);
	button->setIcon(icon);
	button->setIconSize(QSize(14, 14));
	button->setFixedSize(36, 30);
	button->setAutoRaise(true);
	button->setCursor(Qt::PointingHandCursor);
	button->setFocusPolicy(Qt::NoFocus);
	button->setToolTip(text);
	button->setAccessibleName(text);
	return button;
}

} // namespace

WindowCaptionButtons::WindowCaptionButtons(QWidget *parent) : QWidget(parent)
{
	setObjectName(QStringLiteral("PlayTapeCaptionButtons"));
	setAttribute(Qt::WA_StyledBackground, true);
	setAccessibleName(tr_text("PlayTape.Window.Controls", "Sterowanie oknem"));

	auto *layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(2);

	const QColor icon_color("#CBD5E1");
	m_minimize = make_button(QStringLiteral("PlayTapeWindowMinimize"), IconHelper::minimize_icon(14, icon_color),
				 tr_text("PlayTape.Window.Minimize", "Minimalizuj"), this);
	m_maximize = make_button(QStringLiteral("PlayTapeWindowMaximize"), IconHelper::maximize_icon(14, icon_color),
				 tr_text("PlayTape.Window.Maximize", "Maksymalizuj"), this);
	m_close = make_button(QStringLiteral("PlayTapeWindowClose"), IconHelper::close_icon(14, icon_color),
			      tr_text("PlayTape.Window.Close", "Zamknij"), this);
	layout->addWidget(m_minimize);
	layout->addWidget(m_maximize);
	layout->addWidget(m_close);

	connect(m_minimize, &QToolButton::clicked, this, [this]() {
		if (m_window) {
			m_window->showMinimized();
		}
	});
	connect(m_maximize, &QToolButton::clicked, this, [this]() {
		if (!m_window) return;
		if (m_window->isMaximized() || m_window->isFullScreen()) {
			m_window->showNormal();
		} else {
			m_window->showMaximized();
		}
	});
	connect(m_close, &QToolButton::clicked, this, [this]() {
		if (m_window) {
			m_window->close();
		}
	});

	hide();
}

void WindowCaptionButtons::set_window(QWidget *window)
{
	if (m_window) {
		m_window->removeEventFilter(this);
	}
	m_window = window;
	if (m_window) {
		m_window->installEventFilter(this);
	}

	const bool custom_frame = m_window && m_window->property("playtapeCustomFrame").toBool();
	setVisible(custom_frame);
	update_state();
}

void WindowCaptionButtons::update_state()
{
	const bool maximized = m_window && (m_window->isMaximized() || m_window->isFullScreen());
	if (maximized) {
		m_maximize->setIcon(IconHelper::restore_icon(14, QColor("#CBD5E1")));
	} else {
		m_maximize->setIcon(IconHelper::maximize_icon(14, QColor("#CBD5E1")));
	}
	const QString text = maximized ? tr_text("PlayTape.Window.Restore", "Przywróć")
				       : tr_text("PlayTape.Window.Maximize", "Maksymalizuj");
	m_maximize->setToolTip(text);
	m_maximize->setAccessibleName(text);
	m_maximize->setProperty("playtapeRestoreMode", maximized);
}

bool WindowCaptionButtons::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_window && (event->type() == QEvent::WindowStateChange || event->type() == QEvent::Show)) {
		update_state();
	}
	return QWidget::eventFilter(watched, event);
}

} // namespace playtape::frontend
