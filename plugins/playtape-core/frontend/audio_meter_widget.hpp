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

	QColor m_bg_color{0x13, 0x16, 0x1c};
	QColor m_border_color{0x23, 0x28, 0x34};
	QColor m_nominal_color{0x00, 0xd2, 0xc4}; // PlayTape Cyan
	QColor m_warning_color{0xea, 0xb3, 0x08}; // Warning Yellow
	QColor m_error_color{0xef, 0x44, 0x44};   // Peak Red
	QColor m_clip_color{0xff, 0x22, 0x22};    // Bright Clip Red
};

} // namespace playtape::frontend
