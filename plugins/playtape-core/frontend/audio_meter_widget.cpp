#include "audio_meter_widget.hpp"

#include "workspace_theme.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>

namespace playtape::frontend {

namespace {

constexpr int k_segments = 60;
constexpr qreal k_scale_width = 30;
constexpr qreal k_bar_width = 22;

// Green up to -18 dBFS, amber up to -6, red above.
const char *zone_token(int upper_db)
{
	if (upper_db > -6) return "@danger@";
	return upper_db > -18 ? "@warning@" : "@success@";
}

qreal height_of(const QRectF &area, float db)
{
	return area.bottom() - (db + 60.0f) / 60.0f * area.height();
}

} // namespace

AudioMeterWidget::AudioMeterWidget(QWidget *parent) : QWidget(parent)
{
	setFixedWidth(static_cast<int>(k_scale_width + k_bar_width));
	setMinimumHeight(150);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

	m_peak_hold_timer.start();
	m_clip_timer.start();
}

void AudioMeterWidget::set_levels(float magnitude_db, float peak_db, bool clipping)
{
	m_magnitude_db = std::clamp(magnitude_db, -60.0f, 0.0f);
	const float peak = std::clamp(peak_db, -60.0f, 0.0f);

	if (clipping || peak_db >= -0.1f) {
		m_clipping = true;
		m_clip_timer.restart();
	} else if (m_clip_timer.elapsed() > 1500) {
		m_clipping = false;
	}

	if (peak > m_peak_hold_db) {
		m_peak_hold_db = peak;
		m_peak_hold_timer.restart();
	} else if (m_peak_hold_timer.elapsed() > 1000) {
		// Smooth decay: ~20 dB per second
		const float decay = (m_peak_hold_timer.elapsed() - 1000) * 0.02f;
		m_peak_hold_db = std::max(-60.0f, m_peak_hold_db - decay);
	}

	if (isVisible()) {
		update();
	}
}

void AudioMeterWidget::reset_levels()
{
	m_magnitude_db = -60.0f;
	m_peak_hold_db = -60.0f;
	m_clipping = false;
	if (isVisible()) {
		update();
	}
}

void AudioMeterWidget::paint_segments(QPainter &painter, const QRectF &area) const
{
	const int lit = static_cast<int>(std::lround(m_magnitude_db + 60.0f));
	const qreal step = area.height() / k_segments;
	for (int i = 0; i < k_segments; ++i) {
		const bool clip_mark = m_clipping && i == k_segments - 1;
		QColor colour = theme_color(zone_token(i - k_segments + 1));
		if (i >= lit && !clip_mark) colour.setAlpha(34);
		painter.fillRect(QRectF(k_scale_width, area.bottom() - (i + 1) * step + 1, k_bar_width,
					std::max<qreal>(1.0, step - 1)),
				 colour);
	}
	if (m_peak_hold_db > -60.0f) {
		painter.fillRect(QRectF(k_scale_width, height_of(area, m_peak_hold_db), k_bar_width, 2), Qt::white);
	}
}

void AudioMeterWidget::paint_scale(QPainter &painter, const QRectF &area) const
{
	QFont small = font();
	small.setPixelSize(10);
	painter.setFont(small);
	painter.setPen(theme_color("@textMuted@"));
	for (const int db : {0, -6, -12, -18, -24, -36, -48, -60}) {
		painter.drawText(QRectF(0, height_of(area, static_cast<float>(db)) - 7, k_scale_width - 6, 14),
				 Qt::AlignRight | Qt::AlignVCenter, QString::number(db));
	}
}

void AudioMeterWidget::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	const QRectF area = QRectF(rect()).adjusted(0, 7, 0, -7);
	paint_segments(painter, area);
	paint_scale(painter, area);
}

} // namespace playtape::frontend
