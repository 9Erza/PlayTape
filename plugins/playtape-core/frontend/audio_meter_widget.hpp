#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QWidget>

namespace playtape::frontend {

// APP-04: a vertical level meter, one segment per dB from -60 to 0 dBFS, with its scale.
class AudioMeterWidget : public QWidget {
	Q_OBJECT

public:
	explicit AudioMeterWidget(QWidget *parent = nullptr);

	void set_levels(float magnitude_db, float peak_db, bool clipping);
	void reset_levels();

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	void paint_segments(QPainter &painter, const QRectF &area) const;
	void paint_scale(QPainter &painter, const QRectF &area) const;

	float m_magnitude_db = -60.0f;
	float m_peak_hold_db = -60.0f;
	bool m_clipping = false;

	QElapsedTimer m_peak_hold_timer;
	QElapsedTimer m_clip_timer;
};

} // namespace playtape::frontend
