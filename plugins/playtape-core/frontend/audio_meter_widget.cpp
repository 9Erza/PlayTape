#include "audio_meter_widget.hpp"

#include <QPainter>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>

namespace playtape::frontend {

AudioMeterWidget::AudioMeterWidget(QWidget *parent)
	: QWidget(parent)
{
	setFixedHeight(16);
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

int AudioMeterWidget::lit_segments(float norm) const
{
	constexpr int segments = 18;
	int lit = static_cast<int>(norm * segments + 0.5f);
	return m_clipping ? std::max(lit, segments - 2) : lit;
}

QColor AudioMeterWidget::segment_color(int index, int lit) const
{
	constexpr int segments = 18;
	if (index >= lit) return QColor(0x24, 0x1e, 0x4d); // unlit segment (surface2-dark)
	if (index >= segments - 3) return m_clipping ? m_clip_color : m_error_color;
	if (index >= segments - 6) return m_warning_color;
	return m_nominal_color;
}

void AudioMeterWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const int w = width();
	const int h = height();
	p.fillRect(0, 0, w, h, m_bg_color);

	// AP-06a: segmented level meter (mock AP5) — squares lit by magnitude, amber/red near the top.
	const int clip_box_w = 10;
	const int bar_max_w = w - clip_box_w - 6;
	if (bar_max_w <= 0) return;
	const float norm_mag = std::clamp((m_magnitude_db + 60.0f) / 60.0f, 0.0f, 1.0f);
	constexpr int segments = 18;
	constexpr int gap = 2;
	const int seg_w = std::max(2, (bar_max_w - (segments - 1) * gap) / segments);
	const int lit = lit_segments(norm_mag);
	p.setPen(Qt::NoPen);
	for (int i = 0; i < segments; ++i) {
		p.setBrush(segment_color(i, lit));
		p.drawRoundedRect(QRect(2 + i * (seg_w + gap), 2, seg_w, h - 4), 2, 2);
	}

	// Clip Indicator Box
	const int clip_x = w - clip_box_w - 2;
	p.setBrush(m_clipping ? m_clip_color : QColor(0x24, 0x1e, 0x4d));
	p.drawRoundedRect(QRect(clip_x, 2, clip_box_w, h - 4), 2, 2);
}

} // namespace playtape::frontend
