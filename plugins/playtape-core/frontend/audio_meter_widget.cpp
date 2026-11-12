#include "audio_meter_widget.hpp"

#include <QPainter>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>

namespace playtape::frontend {

AudioMeterWidget::AudioMeterWidget(QWidget *parent)
	: QWidget(parent)
{
	setFixedHeight(14);
	setMinimumWidth(120);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

	m_peak_hold_timer.start();
	m_clip_timer.start();
}

void AudioMeterWidget::set_levels(float magnitude_db, float peak_db, bool clipping)
{
	m_magnitude_db = std::clamp(magnitude_db, -60.0f, 0.0f);
	m_peak_db = std::clamp(peak_db, -60.0f, 0.0f);

	if (clipping || peak_db >= -0.1f) {
		m_clipping = true;
		m_clip_timer.restart();
	} else if (m_clip_timer.elapsed() > 1500) {
		m_clipping = false;
	}

	if (m_peak_db > m_peak_hold_db) {
		m_peak_hold_db = m_peak_db;
		m_peak_hold_timer.restart();
	} else if (m_peak_hold_timer.elapsed() > 1000) {
		// Smooth decay: ~20 dB per second
		float decay = (m_peak_hold_timer.elapsed() - 1000) * 0.02f;
		m_peak_hold_db = std::max(-60.0f, m_peak_hold_db - decay);
	}

	if (isVisible()) {
		update();
	}
}

void AudioMeterWidget::reset_levels()
{
	m_magnitude_db = -60.0f;
	m_peak_db = -60.0f;
	m_peak_hold_db = -60.0f;
	m_clipping = false;
	if (isVisible()) {
		update();
	}
}

void AudioMeterWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, false);

	const int w = width();
	const int h = height();
	const int clip_box_w = 10;
	const int bar_max_w = w - clip_box_w - 4;

	// Draw Background
	p.fillRect(0, 0, w, h, m_bg_color);
	p.setPen(m_border_color);
	p.drawRect(0, 0, w - 1, h - 1);

	// Compute linear position from dB (-60 to 0)
	float norm_mag = (m_magnitude_db + 60.0f) / 60.0f;
	norm_mag = std::clamp(norm_mag, 0.0f, 1.0f);
	int fill_w = static_cast<int>(norm_mag * bar_max_w);

	if (fill_w > 0) {
		// Multi-stop gradient for the active volume bar
		QLinearGradient grad(2, 2, bar_max_w, 2);
		grad.setColorAt(0.0f, m_nominal_color);  // -60 dB
		grad.setColorAt(0.70f, m_nominal_color); // -18 dB
		grad.setColorAt(0.85f, m_warning_color); // -9 dB
		grad.setColorAt(1.0f, m_error_color);    // 0 dB

		p.fillRect(2, 2, fill_w, h - 4, grad);
	}

	// Peak Hold Line
	float norm_peak = (m_peak_hold_db + 60.0f) / 60.0f;
	norm_peak = std::clamp(norm_peak, 0.0f, 1.0f);
	int peak_x = 2 + static_cast<int>(norm_peak * (bar_max_w - 2));
	if (peak_x > 2 && norm_peak > 0.05f) {
		p.setPen(QColor(0xff, 0xff, 0xff, 220));
		p.drawLine(peak_x, 2, peak_x, h - 3);
	}

	// Clip Indicator Box
	int clip_x = w - clip_box_w - 2;
	if (m_clipping) {
		p.fillRect(clip_x, 2, clip_box_w, h - 4, m_clip_color);
	} else {
		p.fillRect(clip_x, 2, clip_box_w, h - 4, QColor(0x23, 0x28, 0x34));
	}
	p.setPen(QColor(0x33, 0x3d, 0x4d));
	p.drawRect(clip_x, 2, clip_box_w, h - 4);
}

} // namespace playtape::frontend
