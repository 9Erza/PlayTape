#include "icon_helper.hpp"

#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <QPainter>
#include <QPainterPath>

namespace playtape::frontend {

namespace {

QPixmap create_base_pixmap(int size)
{
	QPixmap pm(size, size);
	pm.fill(Qt::transparent);
	return pm;
}

void setup_painter(QPainter &p)
{
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::SmoothPixmapTransform, true);
}

} // namespace

QIcon IconHelper::gamepad_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Body of gamepad
	QRectF body(s * 0.12f, s * 0.28f, s * 0.76f, s * 0.44f);
	p.drawRoundedRect(body, s * 0.16f, s * 0.16f);

	// D-pad (cross) on left
	float cx = s * 0.32f;
	float cy = s * 0.50f;
	float arm = s * 0.09f;
	p.drawLine(QPointF(cx - arm, cy), QPointF(cx + arm, cy));
	p.drawLine(QPointF(cx, cy - arm), QPointF(cx, cy + arm));

	// Action buttons (dots) on right
	p.setBrush(color);
	float bx = s * 0.68f;
	float by = s * 0.50f;
	float r = s * 0.045f;
	p.drawEllipse(QPointF(bx, by - arm * 0.7f), r, r);
	p.drawEllipse(QPointF(bx, by + arm * 0.7f), r, r);
	p.drawEllipse(QPointF(bx - arm * 0.7f, by), r, r);
	p.drawEllipse(QPointF(bx + arm * 0.7f, by), r, r);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::home_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath roof;
	roof.moveTo(s * 0.16f, s * 0.48f);
	roof.lineTo(s * 0.50f, s * 0.16f);
	roof.lineTo(s * 0.84f, s * 0.48f);
	p.drawPath(roof);
	p.drawRect(QRectF(s * 0.27f, s * 0.42f, s * 0.46f, s * 0.42f));
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawRect(QRectF(s * 0.44f, s * 0.62f, s * 0.12f, s * 0.22f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::activity_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath pulse;
	pulse.moveTo(s * 0.08f, s * 0.52f);
	pulse.lineTo(s * 0.34f, s * 0.52f);
	pulse.lineTo(s * 0.44f, s * 0.26f);
	pulse.lineTo(s * 0.58f, s * 0.74f);
	pulse.lineTo(s * 0.68f, s * 0.52f);
	pulse.lineTo(s * 0.92f, s * 0.52f);
	p.drawPath(pulse);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::zap_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	QPainterPath bolt;
	bolt.moveTo(s * 0.54f, s * 0.06f);
	bolt.lineTo(s * 0.28f, s * 0.54f);
	bolt.lineTo(s * 0.46f, s * 0.54f);
	bolt.lineTo(s * 0.38f, s * 0.94f);
	bolt.lineTo(s * 0.72f, s * 0.42f);
	bolt.lineTo(s * 0.53f, s * 0.42f);
	bolt.closeSubpath();
	p.drawPath(bolt);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::grid_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	const float cell = s * 0.34f;
	const float gap = s * 0.12f;
	const float x0 = (s - 2 * cell - gap) / 2;
	for (int row = 0; row < 2; ++row) {
		for (int col = 0; col < 2; ++col) {
			p.drawRoundedRect(QRectF(x0 + col * (cell + gap), x0 + row * (cell + gap), cell, cell),
						  s * 0.06f, s * 0.06f);
		}
	}

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::list_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(color);
	const float rows[] = {0.26f, 0.50f, 0.74f};
	for (const float ry : rows) {
		p.drawEllipse(QPointF(s * 0.22f, s * ry), s * 0.045f, s * 0.045f);
		p.drawLine(QPointF(s * 0.36f, s * ry), QPointF(s * 0.88f, s * ry));
	}

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::alert_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath tri;
	tri.moveTo(s * 0.50f, s * 0.14f);
	tri.lineTo(s * 0.90f, s * 0.84f);
	tri.lineTo(s * 0.10f, s * 0.84f);
	tri.closeSubpath();
	p.drawPath(tri);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawRect(QRectF(s * 0.475f, s * 0.40f, s * 0.05f, s * 0.26f));
	p.drawEllipse(QPointF(s * 0.50f, s * 0.74f), s * 0.035f, s * 0.035f);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::send_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath plane;
	plane.moveTo(s * 0.90f, s * 0.10f);
	plane.lineTo(s * 0.24f, s * 0.44f);
	plane.lineTo(s * 0.50f, s * 0.52f);
	plane.lineTo(s * 0.64f, s * 0.88f);
	plane.closeSubpath();
	p.drawPath(plane);
	p.drawLine(QPointF(s * 0.50f, s * 0.52f), QPointF(s * 0.90f, s * 0.10f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::film_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Film frame outer
	QRectF rect(s * 0.14f, s * 0.16f, s * 0.72f, s * 0.68f);
	p.drawRoundedRect(rect, s * 0.10f, s * 0.10f);

	// Perforations
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	float perf_h = s * 0.10f;
	float perf_w = s * 0.08f;
	p.drawRect(QRectF(s * 0.22f, s * 0.22f, perf_w, perf_h));
	p.drawRect(QRectF(s * 0.46f, s * 0.22f, perf_w, perf_h));
	p.drawRect(QRectF(s * 0.70f, s * 0.22f, perf_w, perf_h));

	p.drawRect(QRectF(s * 0.22f, s * 0.68f, perf_w, perf_h));
	p.drawRect(QRectF(s * 0.46f, s * 0.68f, perf_w, perf_h));
	p.drawRect(QRectF(s * 0.70f, s * 0.68f, perf_w, perf_h));

	// Center play arrow
	QPainterPath triangle;
	triangle.moveTo(s * 0.42f, s * 0.42f);
	triangle.lineTo(s * 0.58f, s * 0.50f);
	triangle.lineTo(s * 0.42f, s * 0.58f);
	triangle.closeSubpath();
	p.drawPath(triangle);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::studio_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Canvas layer 1 (back)
	QRectF back(s * 0.25f, s * 0.14f, s * 0.60f, s * 0.52f);
	p.drawRoundedRect(back, s * 0.08f, s * 0.08f);

	// Canvas layer 2 (front)
	p.setBrush(QColor("#13161c"));
	QRectF front(s * 0.15f, s * 0.32f, s * 0.60f, s * 0.52f);
	p.drawRoundedRect(front, s * 0.08f, s * 0.08f);

	// Crosshair in front layer
	p.setPen(QPen(color, s * 0.06f));
	float cx = front.center().x();
	float cy = front.center().y();
	float r = s * 0.08f;
	p.drawLine(QPointF(cx - r, cy), QPointF(cx + r, cy));
	p.drawLine(QPointF(cx, cy - r), QPointF(cx, cy + r));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::settings_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	float cx = s * 0.5f;
	float cy = s * 0.5f;
	float r_outer = s * 0.32f;
	float r_inner = s * 0.16f;

	// Draw 6 cog teeth
	for (int i = 0; i < 6; ++i) {
		float angle = i * 3.14159f / 3.0f;
		float dx = std::cos(angle);
		float dy = std::sin(angle);
		p.drawLine(QPointF(cx + dx * (r_outer - s * 0.05f), cy + dy * (r_outer - s * 0.05f)),
		           QPointF(cx + dx * (r_outer + s * 0.08f), cy + dy * (r_outer + s * 0.08f)));
	}

	p.drawEllipse(QPointF(cx, cy), r_outer, r_outer);
	p.drawEllipse(QPointF(cx, cy), r_inner, r_inner);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::back_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath arrow;
	arrow.moveTo(s * 0.70f, s * 0.25f);
	arrow.lineTo(s * 0.70f, s * 0.45f);
	arrow.quadTo(s * 0.70f, s * 0.65f, s * 0.45f, s * 0.65f);
	arrow.lineTo(s * 0.26f, s * 0.65f);
	p.drawPath(arrow);

	// Arrowhead pointing left
	QPainterPath head;
	head.moveTo(s * 0.40f, s * 0.50f);
	head.lineTo(s * 0.24f, s * 0.65f);
	head.lineTo(s * 0.40f, s * 0.80f);
	p.drawPath(head);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::eye_icon(bool visible, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Eye contour
	QPainterPath eye;
	eye.moveTo(s * 0.15f, s * 0.50f);
	eye.quadTo(s * 0.50f, s * 0.18f, s * 0.85f, s * 0.50f);
	eye.quadTo(s * 0.50f, s * 0.82f, s * 0.15f, s * 0.50f);
	p.drawPath(eye);

	// Pupil
	p.setBrush(color);
	p.drawEllipse(QPointF(s * 0.50f, s * 0.50f), s * 0.12f, s * 0.12f);

	if (!visible) {
		p.setPen(QPen(QColor("#ef4444"), s * 0.11f, Qt::SolidLine, Qt::RoundCap));
		p.drawLine(QPointF(s * 0.20f, s * 0.80f), QPointF(s * 0.80f, s * 0.20f));
	}

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::lock_icon(bool locked, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Body
	QRectF body(s * 0.22f, s * 0.45f, s * 0.56f, s * 0.42f);
	p.drawRoundedRect(body, s * 0.08f, s * 0.08f);

	// Shackle
	QPainterPath shackle;
	if (locked) {
		shackle.moveTo(s * 0.34f, s * 0.45f);
		shackle.lineTo(s * 0.34f, s * 0.30f);
		shackle.arcTo(QRectF(s * 0.34f, s * 0.16f, s * 0.32f, s * 0.28f), 180, -180);
		shackle.lineTo(s * 0.66f, s * 0.45f);
	} else {
		// Open shackle
		shackle.moveTo(s * 0.34f, s * 0.45f);
		shackle.lineTo(s * 0.34f, s * 0.26f);
		shackle.arcTo(QRectF(s * 0.34f, s * 0.12f, s * 0.32f, s * 0.28f), 180, -180);
		shackle.lineTo(s * 0.66f, s * 0.32f);
	}
	p.drawPath(shackle);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::arrow_up_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.12f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

	QPainterPath path;
	path.moveTo(s * 0.22f, s * 0.62f);
	path.lineTo(s * 0.50f, s * 0.34f);
	path.lineTo(s * 0.78f, s * 0.62f);
	p.drawPath(path);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::arrow_down_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.12f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

	QPainterPath path;
	path.moveTo(s * 0.22f, s * 0.38f);
	path.lineTo(s * 0.50f, s * 0.66f);
	path.lineTo(s * 0.78f, s * 0.38f);
	p.drawPath(path);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::save_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Disk outline with clipped top-right corner
	QPainterPath disk;
	disk.moveTo(s * 0.20f, s * 0.20f);
	disk.lineTo(s * 0.66f, s * 0.20f);
	disk.lineTo(s * 0.80f, s * 0.34f);
	disk.lineTo(s * 0.80f, s * 0.80f);
	disk.lineTo(s * 0.20f, s * 0.80f);
	disk.closeSubpath();
	p.drawPath(disk);

	// Shutter rectangle
	p.drawRect(QRectF(s * 0.34f, s * 0.20f, s * 0.32f, s * 0.24f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::pin_icon(bool pinned, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(pinned ? color : Qt::NoBrush);

	// Pushpin head
	QRectF head(s * 0.28f, s * 0.20f, s * 0.44f, s * 0.32f);
	p.drawRoundedRect(head, s * 0.08f, s * 0.08f);

	// Needle
	p.drawLine(QPointF(s * 0.50f, s * 0.52f), QPointF(s * 0.50f, s * 0.82f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::refresh_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.10f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QRectF arc_rect(s * 0.20f, s * 0.20f, s * 0.60f, s * 0.60f);
	p.drawArc(arc_rect, 45 * 16, 270 * 16);

	// Arrowhead
	QPainterPath arrow;
	arrow.moveTo(s * 0.65f, s * 0.18f);
	arrow.lineTo(s * 0.78f, s * 0.28f);
	arrow.lineTo(s * 0.60f, s * 0.34f);
	p.drawPath(arrow);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::folder_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QPainterPath folder;
	folder.moveTo(s * 0.15f, s * 0.30f);
	folder.lineTo(s * 0.40f, s * 0.30f);
	folder.lineTo(s * 0.50f, s * 0.38f);
	folder.lineTo(s * 0.85f, s * 0.38f);
	folder.lineTo(s * 0.85f, s * 0.74f);
	folder.lineTo(s * 0.15f, s * 0.74f);
	folder.closeSubpath();
	p.drawPath(folder);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::play_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	QPainterPath triangle;
	triangle.moveTo(s * 0.28f, s * 0.20f);
	triangle.lineTo(s * 0.78f, s * 0.50f);
	triangle.lineTo(s * 0.28f, s * 0.80f);
	triangle.closeSubpath();
	p.drawPath(triangle);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::fit_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Screen outline
	p.drawRoundedRect(QRectF(s * 0.16f, s * 0.22f, s * 0.68f, s * 0.56f), s * 0.06f, s * 0.06f);

	// Corner brackets
	float o = s * 0.08f;
	p.drawLine(QPointF(s * 0.26f, s * 0.34f + o), QPointF(s * 0.26f, s * 0.34f));
	p.drawLine(QPointF(s * 0.26f, s * 0.34f), QPointF(s * 0.26f + o, s * 0.34f));

	p.drawLine(QPointF(s * 0.74f - o, s * 0.66f), QPointF(s * 0.74f, s * 0.66f));
	p.drawLine(QPointF(s * 0.74f, s * 0.66f), QPointF(s * 0.74f, s * 0.66f - o));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::center_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	float cx = s * 0.5f;
	float cy = s * 0.5f;
	float r = s * 0.28f;
	p.drawEllipse(QPointF(cx, cy), r, r);

	p.drawLine(QPointF(cx - s * 0.36f, cy), QPointF(cx - s * 0.16f, cy));
	p.drawLine(QPointF(cx + s * 0.16f, cy), QPointF(cx + s * 0.36f, cy));
	p.drawLine(QPointF(cx, cy - s * 0.36f), QPointF(cx, cy - s * 0.16f));
	p.drawLine(QPointF(cx, cy + s * 0.16f), QPointF(cx, cy + s * 0.36f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::stretch_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Horizontal double arrow
	p.drawLine(QPointF(s * 0.22f, s * 0.50f), QPointF(s * 0.78f, s * 0.50f));

	// Left arrowhead
	p.drawLine(QPointF(s * 0.36f, s * 0.36f), QPointF(s * 0.22f, s * 0.50f));
	p.drawLine(QPointF(s * 0.36f, s * 0.64f), QPointF(s * 0.22f, s * 0.50f));

	// Right arrowhead
	p.drawLine(QPointF(s * 0.64f, s * 0.36f), QPointF(s * 0.78f, s * 0.50f));
	p.drawLine(QPointF(s * 0.64f, s * 0.64f), QPointF(s * 0.78f, s * 0.50f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::reset_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.10f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	QRectF arc_rect(s * 0.20f, s * 0.20f, s * 0.60f, s * 0.60f);
	p.drawArc(arc_rect, -45 * 16, 270 * 16);

	// Arrowhead
	QPainterPath arrow;
	arrow.moveTo(s * 0.35f, s * 0.18f);
	arrow.lineTo(s * 0.22f, s * 0.28f);
	arrow.lineTo(s * 0.40f, s * 0.34f);
	p.drawPath(arrow);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::volume_icon(bool muted, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(color);

	// Speaker body
	QPainterPath horn;
	horn.moveTo(s * 0.18f, s * 0.38f);
	horn.lineTo(s * 0.32f, s * 0.38f);
	horn.lineTo(s * 0.52f, s * 0.22f);
	horn.lineTo(s * 0.52f, s * 0.78f);
	horn.lineTo(s * 0.32f, s * 0.62f);
	horn.lineTo(s * 0.18f, s * 0.62f);
	horn.closeSubpath();
	p.drawPath(horn);

	p.setBrush(Qt::NoBrush);

	if (muted) {
		p.setPen(QPen(QColor("#ef4444"), s * 0.10f, Qt::SolidLine, Qt::RoundCap));
		p.drawLine(QPointF(s * 0.64f, s * 0.38f), QPointF(s * 0.84f, s * 0.62f));
		p.drawLine(QPointF(s * 0.84f, s * 0.38f), QPointF(s * 0.64f, s * 0.62f));
	} else {
		// Sound wave arc
		QRectF arc(s * 0.42f, s * 0.32f, s * 0.34f, s * 0.36f);
		p.drawArc(arc, -60 * 16, 120 * 16);
	}

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::mic_icon(bool muted, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Capsule
	QRectF capsule(s * 0.38f, s * 0.18f, s * 0.24f, s * 0.40f);
	p.drawRoundedRect(capsule, s * 0.12f, s * 0.12f);

	// Arc under capsule
	QRectF u_arc(s * 0.28f, s * 0.32f, s * 0.44f, s * 0.34f);
	p.drawArc(u_arc, 0, -180 * 16);

	// Stand
	p.drawLine(QPointF(s * 0.50f, s * 0.66f), QPointF(s * 0.50f, s * 0.80f));
	p.drawLine(QPointF(s * 0.34f, s * 0.80f), QPointF(s * 0.66f, s * 0.80f));

	if (muted) {
		p.setPen(QPen(QColor("#ef4444"), s * 0.10f, Qt::SolidLine, Qt::RoundCap));
		p.drawLine(QPointF(s * 0.24f, s * 0.80f), QPointF(s * 0.76f, s * 0.20f));
	}

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::filters_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap));
	p.setBrush(color);

	// Three sliders
	float x1 = s * 0.30f;
	float x2 = s * 0.50f;
	float x3 = s * 0.70f;

	p.drawLine(QPointF(x1, s * 0.20f), QPointF(x1, s * 0.80f));
	p.drawLine(QPointF(x2, s * 0.20f), QPointF(x2, s * 0.80f));
	p.drawLine(QPointF(x3, s * 0.20f), QPointF(x3, s * 0.80f));

	float r = s * 0.06f;
	p.drawEllipse(QPointF(x1, s * 0.40f), r, r);
	p.drawEllipse(QPointF(x2, s * 0.65f), r, r);
	p.drawEllipse(QPointF(x3, s * 0.35f), r, r);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::chevron_down_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.12f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

	QPainterPath path;
	path.moveTo(s * 0.25f, s * 0.40f);
	path.lineTo(s * 0.50f, s * 0.65f);
	path.lineTo(s * 0.75f, s * 0.40f);
	p.drawPath(path);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::chevron_up_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.12f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

	QPainterPath path;
	path.moveTo(s * 0.25f, s * 0.60f);
	path.lineTo(s * 0.50f, s * 0.35f);
	path.lineTo(s * 0.75f, s * 0.60f);
	p.drawPath(path);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::pause_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	float bar_w = s * 0.22f;
	float bar_h = s * 0.60f;
	float top_y = s * 0.20f;
	p.drawRoundedRect(QRectF(s * 0.22f, top_y, bar_w, bar_h), s * 0.06f, s * 0.06f);
	p.drawRoundedRect(QRectF(s * 0.56f, top_y, bar_w, bar_h), s * 0.06f, s * 0.06f);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::stop_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	QRectF sq(s * 0.24f, s * 0.24f, s * 0.52f, s * 0.52f);
	p.drawRoundedRect(sq, s * 0.08f, s * 0.08f);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::scissors_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.10f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Handle rings
	float r = s * 0.14f;
	p.drawEllipse(QPointF(s * 0.30f, s * 0.32f), r, r);
	p.drawEllipse(QPointF(s * 0.30f, s * 0.68f), r, r);

	// Blades crossing
	p.drawLine(QPointF(s * 0.42f, s * 0.38f), QPointF(s * 0.82f, s * 0.72f));
	p.drawLine(QPointF(s * 0.42f, s * 0.62f), QPointF(s * 0.82f, s * 0.28f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::trash_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	// Lid handle and bar
	p.drawLine(QPointF(s * 0.40f, s * 0.18f), QPointF(s * 0.60f, s * 0.18f));
	p.drawLine(QPointF(s * 0.20f, s * 0.26f), QPointF(s * 0.80f, s * 0.26f));

	// Can body
	QPainterPath can;
	can.moveTo(s * 0.26f, s * 0.32f);
	can.lineTo(s * 0.30f, s * 0.84f);
	can.lineTo(s * 0.70f, s * 0.84f);
	can.lineTo(s * 0.74f, s * 0.32f);
	p.drawPath(can);

	// Vertical lines inside can
	p.drawLine(QPointF(s * 0.42f, s * 0.40f), QPointF(s * 0.42f, s * 0.74f));
	p.drawLine(QPointF(s * 0.58f, s * 0.40f), QPointF(s * 0.58f, s * 0.74f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::plus_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	const qreal s = size;
	p.setPen(QPen(color, s * 0.12, Qt::SolidLine, Qt::RoundCap));
	p.drawLine(QPointF(s * 0.22, s * 0.50), QPointF(s * 0.78, s * 0.50));
	p.drawLine(QPointF(s * 0.50, s * 0.22), QPointF(s * 0.50, s * 0.78));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::more_vert_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	float cx = s * 0.50f;
	float r = s * 0.08f;
	p.drawEllipse(QPointF(cx, s * 0.22f), r, r);
	p.drawEllipse(QPointF(cx, s * 0.50f), r, r);
	p.drawEllipse(QPointF(cx, s * 0.78f), r, r);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::star_icon(bool filled, int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	if (filled) {
		p.setPen(Qt::NoPen);
		p.setBrush(color);
	} else {
		p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.setBrush(Qt::NoBrush);
	}

	// 5-pointed star
	QPainterPath star;
	float cx = s * 0.5f;
	float cy = s * 0.5f;
	float r_outer = s * 0.42f;
	float r_inner = s * 0.18f;

	for (int i = 0; i < 5; ++i) {
		float angle_out = -M_PI / 2.0f + i * 2.0f * M_PI / 5.0f;
		float x_out = cx + r_outer * std::cos(angle_out);
		float y_out = cy + r_outer * std::sin(angle_out);

		float angle_in = angle_out + M_PI / 5.0f;
		float x_in = cx + r_inner * std::cos(angle_in);
		float y_in = cy + r_inner * std::sin(angle_in);

		if (i == 0) {
			star.moveTo(x_out, y_out);
		} else {
			star.lineTo(x_out, y_out);
		}
		star.lineTo(x_in, y_in);
	}
	star.closeSubpath();
	p.drawPath(star);

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::close_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.12f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);

	p.drawLine(QPointF(s * 0.25f, s * 0.25f), QPointF(s * 0.75f, s * 0.75f));
	p.drawLine(QPointF(s * 0.75f, s * 0.25f), QPointF(s * 0.25f, s * 0.75f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::minimize_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.10f, Qt::SolidLine, Qt::RoundCap));
	p.drawLine(QPointF(s * 0.24f, s * 0.62f), QPointF(s * 0.76f, s * 0.62f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::maximize_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.09f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	p.drawRect(QRectF(s * 0.24f, s * 0.24f, s * 0.52f, s * 0.52f));

	p.end();
	return QIcon(pm);
}

QIcon IconHelper::restore_icon(int size, const QColor &color)
{
	QPixmap pm = create_base_pixmap(size);
	QPainter p(&pm);
	setup_painter(p);

	float s = static_cast<float>(size);
	p.setPen(QPen(color, s * 0.08f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	p.drawRect(QRectF(s * 0.32f, s * 0.20f, s * 0.44f, s * 0.44f));
	p.drawRect(QRectF(s * 0.20f, s * 0.32f, s * 0.44f, s * 0.44f));

	p.end();
	return QIcon(pm);
}

} // namespace playtape::frontend
