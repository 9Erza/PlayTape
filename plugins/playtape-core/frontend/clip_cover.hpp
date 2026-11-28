#pragma once

#include <QLabel>
#include <QPainter>
#include <QPainterPath>

namespace playtape::frontend {

class ClipCover final : public QLabel {
public:
	using QLabel::QLabel;

protected:
	void paintEvent(QPaintEvent *) override
	{
		const QPixmap image = pixmap();
		if (image.isNull()) {
			return;
		}
		QPainter painter(this);
		painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
		QPainterPath clip;
		clip.addRoundedRect(rect(), 7, 7);
		painter.setClipPath(clip);
		QRect target(QPoint(), image.size().scaled(size(), Qt::KeepAspectRatioByExpanding));
		target.moveCenter(rect().center());
		painter.drawPixmap(target, image);
	}
};

} // namespace playtape::frontend
