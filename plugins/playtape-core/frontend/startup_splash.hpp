#pragma once

#include <QApplication>
#include <QPainter>
#include <QPixmap>
#include <QSplashScreen>
#include <memory>

namespace playtape::frontend {

// REL-22: no window exists until every module is loaded. Right after an install, while the antivirus
// checks each new file, that takes about a minute, so say that PlayTape is starting.
// Header-only: frontend/obs-main.cpp calls it before any module, this plugin included, is loaded.
inline std::unique_ptr<QSplashScreen> show_startup_splash(bool minimize_flag, bool tray_when_started,
							  const QString &message)
{
	if (minimize_flag || tray_when_started)
		return nullptr;

	const qreal scale = qApp->devicePixelRatio();
	QPixmap card(QSize(440, 150) * scale);
	card.setDevicePixelRatio(scale);
	card.fill(QColor(0x14, 0x15, 0x1c));

	QPainter painter(&card);
	QFont title = painter.font();
	title.setPointSize(22);
	title.setBold(true);
	painter.setFont(title);
	painter.setPen(Qt::white);
	painter.drawText(QRect(0, 20, 440, 60), Qt::AlignCenter, QStringLiteral("PlayTape"));
	painter.end();

	auto splash = std::make_unique<QSplashScreen>(card);
	splash->setAttribute(Qt::WA_ShowWithoutActivating); // never take focus from a game
	splash->show();
	splash->showMessage(message, Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap, Qt::white);
	QApplication::processEvents(); // paint now: module loading blocks this thread
	return splash;
}

} // namespace playtape::frontend
