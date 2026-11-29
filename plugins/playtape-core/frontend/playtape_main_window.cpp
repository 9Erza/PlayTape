#include "playtape_main_window.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QPainter>

namespace playtape::frontend {

PlayTapeMainWindow::PlayTapeMainWindow(QWidget *content, QWidget *parent)
	: QMainWindow(parent)
{
	setObjectName(QStringLiteral("PlayTapeMainWindow"));
	setWindowTitle(QStringLiteral("PlayTape"));
	setWindowIcon(qApp->windowIcon());
	setMinimumSize(960, 540);
	resize(1280, 800);
	setAttribute(Qt::WA_StyledBackground, true);
	if (content) {
		content->setParent(this);
		setCentralWidget(content);
	}
}

void PlayTapeMainWindow::set_custom_frame(bool enabled)
{
	m_custom_frame = enabled;
	setProperty("playtapeCustomFrame", enabled);
	update_frame_inset();
}

void PlayTapeMainWindow::update_frame_inset()
{
	const int inset = m_custom_frame && !isMaximized() && !isFullScreen() ? 1 : 0;
	setContentsMargins(inset, inset, inset, inset);
	update();
}

void PlayTapeMainWindow::changeEvent(QEvent *event)
{
	QMainWindow::changeEvent(event);
	if (event->type() == QEvent::WindowStateChange) {
		update_frame_inset();
	}
}

void PlayTapeMainWindow::paintEvent(QPaintEvent *event)
{
	QMainWindow::paintEvent(event);
	if (contentsMargins().left() == 0) return;

	QPainter painter(this);
	painter.setPen(QColor(79, 70, 99));
	painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

void PlayTapeMainWindow::closeEvent(QCloseEvent *event)
{
	// TrayManager may ignore this event first. If it does not, ask the engine
	// host to close so OBS shuts down through its normal frontend path.
	event->ignore();
	emit close_requested();
}

} // namespace playtape::frontend
