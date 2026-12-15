#pragma once

// The tape of the capture deck: the replay window from -N seconds to now, with the marked moments.
// OBS does not report how full the buffer is, so the tape never pretends to fill up.

#include "frontend/capture_view.hpp"

#include <QWidget>

namespace playtape::frontend {

class BufferTape final : public QWidget {
public:
	explicit BufferTape(QWidget *parent = nullptr);

	void set_view(const CaptureView &view);

	QSize sizeHint() const override { return QSize(700, 54); }
	QSize minimumSizeHint() const override { return QSize(240, 54); }

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	void paint_strip(QPainter &painter, const QRectF &strip) const;
	void paint_idle(QPainter &painter, const QRectF &strip) const;
	void paint_message(QPainter &painter, const QRectF &strip) const;
	void paint_marks(QPainter &painter, const QRectF &strip) const;
	void paint_labels(QPainter &painter, const QRectF &strip) const;
	QString message() const;

	CaptureView m_view;
};

} // namespace playtape::frontend
