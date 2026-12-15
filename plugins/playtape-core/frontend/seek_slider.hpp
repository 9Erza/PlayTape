#pragma once

// The player's position bar: a click jumps there, and a marked moment shows as an amber tick.

#include "workspace_theme.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QSlider>

#include <algorithm>
#include <cmath>

namespace playtape::frontend {

class SeekSlider : public QSlider {
public:
	using QSlider::QSlider;

	// Where the marked moment is, as a share of the clip; negative: nothing marked.
	void set_marker(double share)
	{
		m_marker = share;
		update();
	}

protected:
	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton && width() > 0) {
			const double pos = std::clamp(event->position().x() / width(), 0.0, 1.0);
			const int value = minimum() + static_cast<int>(std::lround(pos * (maximum() - minimum())));
			setValue(value);
			emit sliderMoved(value);
			emit sliderReleased();
		}
		QSlider::mousePressEvent(event);
	}

	void paintEvent(QPaintEvent *event) override
	{
		QSlider::paintEvent(event);
		if (m_marker < 0.0 || m_marker > 1.0) return;
		QPainter painter(this);
		painter.fillRect(QRectF(m_marker * (width() - 3), height() / 2.0 - 7, 3, 14), theme_color("@warning@"));
	}

private:
	double m_marker = -1.0;
};

} // namespace playtape::frontend
