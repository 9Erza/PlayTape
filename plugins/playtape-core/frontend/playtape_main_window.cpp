#include "playtape_main_window.hpp"

#include <QApplication>
#include <QCloseEvent>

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

void PlayTapeMainWindow::closeEvent(QCloseEvent *event)
{
	// TrayManager may ignore this event first. If it does not, ask the engine
	// host to close so OBS shuts down through its normal frontend path.
	event->ignore();
	emit close_requested();
}

} // namespace playtape::frontend
