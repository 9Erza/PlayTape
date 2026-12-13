#pragma once

#include <QWidget>
#include <QColor>
#include <QElapsedTimer>

namespace playtape::frontend {

class AudioMeterWidget : public QWidget {
	Q_OBJECT

public:
	explicit AudioMeterWidget(QWidget *parent = nullptr);
	~AudioMeterWidget() override = default;

	void set_levels(float magnitude_db, float peak_db, bool clipping);
	QColor segment_color(int index, int lit) const;
	int lit_segments(float norm) const;
	void reset_levels();

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	float m_magnitude_db = -60.0f;
	float m_peak_db = -60.0f;
	float m_peak_hold_db = -60.0f;
	bool m_clipping = false;

	QElapsedTimer m_peak_hold_timer;
	QElapsedTimer m_clip_timer;

	QColor m_bg_color{0x0a, 0x09, 0x14};
	QColor m_border_color{0x23, 0x28, 0x34};
	QColor m_nominal_color{0x35, 0xd4, 0x4a}; // A+ success green
	QColor m_warning_color{0xf5, 0xb5, 0x44}; // A+ warning amber
	QColor m_error_color{0xff, 0x5c, 0x5c};   // A+ danger
	QColor m_clip_color{0xff, 0x2a, 0x2a};    // Bright Clip Red
};

} // namespace playtape::frontend
