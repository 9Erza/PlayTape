#pragma once

#include <QWidget>
#include <QString>
#include <QPainter>
#include <QColor>
#include <QFont>
#include <cmath>
#include <algorithm>

namespace playtape::frontend {

class StudioTestPatternCanvas : public QWidget {
	Q_OBJECT

public:
	explicit StudioTestPatternCanvas(QWidget *parent = nullptr)
		: QWidget(parent)
	{
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
		setMinimumSize(320, 180);
	}

	void set_frame(int frame, float sweep_phase, const QString &time_str)
	{
		m_frame_number = frame;
		m_sweep_phase = sweep_phase;
		m_timestamp_str = time_str;
		update();
	}

	int frame_number() const { return m_frame_number; }
	float sweep_phase() const { return m_sweep_phase; }
	QString timestamp_str() const { return m_timestamp_str; }

protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::TextAntialiasing, true);

		// Outer frame fill
		p.fillRect(rect(), QColor("#0B0E14"));

		// 16:9 canvas geometry calculation
		int w = width();
		int h = height();
		int target_w = w;
		int target_h = (w * 9) / 16;
		if (target_h > h) {
			target_h = h;
			target_w = (h * 16) / 9;
		}

		int ox = (w - target_w) / 2;
		int oy = (h - target_h) / 2;
		QRect c(ox, oy, target_w, target_h);

		// Canvas drop shadow / border
		p.setPen(QPen(QColor("#303847"), 2));
		p.setBrush(QColor("#0F131C"));
		p.drawRoundedRect(c, 8, 8);

		p.save();
		p.setClipRect(c);

		// 1. SMPTE 7-bar color pattern (top 38%)
		int bars_h = (int)(c.height() * 0.38f);
		static const QColor smpte_colors[7] = {
			QColor("#C0C0C0"), // 75% White
			QColor("#C0C000"), // Yellow
			QColor("#00C0C0"), // Cyan
			QColor("#00C000"), // Green
			QColor("#C000C0"), // Magenta
			QColor("#C00000"), // Red
			QColor("#0000C0")  // Blue
		};
		int bar_w = c.width() / 7;
		for (int i = 0; i < 7; ++i) {
			int bx = c.left() + i * bar_w;
			int bw = (i == 6) ? (c.right() - bx + 1) : bar_w;
			p.fillRect(bx, c.top(), bw, bars_h, smpte_colors[i]);
		}

		// 2. High-contrast animated spectrum gradient (middle 34%)
		int grad_y = c.top() + bars_h;
		int grad_h = (int)(c.height() * 0.34f);
		QLinearGradient lg(c.left(), 0, c.right(), 0);
		lg.setColorAt(0.00f, QColor("#00F2FE"));
		lg.setColorAt(0.25f, QColor("#4FACFE"));
		lg.setColorAt(0.50f, QColor("#8B7BFF"));
		lg.setColorAt(0.75f, QColor("#FA709A"));
		lg.setColorAt(1.00f, QColor("#FEE140"));
		p.fillRect(c.left(), grad_y, c.width(), grad_h, lg);

		// Dynamic sine wave overlay inside the gradient
		p.setPen(QPen(QColor("#FFFFFF"), 2));
		int wave_points = c.width();
		int prev_wx = c.left();
		int prev_wy = grad_y + grad_h / 2;
		float wave_phase = m_sweep_phase * 6.28318f;
		for (int x = 0; x < wave_points; x += 4) {
			int cur_wx = c.left() + x;
			float rad = (float)x / (float)wave_points * 12.56637f + wave_phase;
			int cur_wy = grad_y + (grad_h / 2) + (int)(std::sin(rad) * (grad_h * 0.35f));
			if (x > 0) {
				p.drawLine(prev_wx, prev_wy, cur_wx, cur_wy);
			}
			prev_wx = cur_wx;
			prev_wy = cur_wy;
		}

		// 3. Dynamic sweeping scanline (laser glow line)
		int laser_x = c.left() + (int)(m_sweep_phase * c.width());
		QLinearGradient laser_grad(laser_x - 12, 0, laser_x + 12, 0);
		laser_grad.setColorAt(0.0f, QColor(53, 213, 161, 0));
		laser_grad.setColorAt(0.5f, QColor(53, 213, 161, 230));
		laser_grad.setColorAt(1.0f, QColor(53, 213, 161, 0));
		p.fillRect(laser_x - 12, c.top(), 24, c.height(), laser_grad);
		p.setPen(QPen(QColor("#FFFFFF"), 2));
		p.drawLine(laser_x, c.top(), laser_x, c.bottom());

		// 4. Grayscale calibration ramp + PLUGE blocks (bottom 28%)
		int gray_y = grad_y + grad_h;
		int gray_h = c.bottom() - gray_y + 1;
		static const QColor gray_steps[6] = {
			QColor("#000000"), // 0% Black
			QColor("#333333"), // 20%
			QColor("#666666"), // 40%
			QColor("#999999"), // 60%
			QColor("#CCCCCC"), // 80%
			QColor("#FFFFFF")  // 100% White
		};
		int g_step_w = c.width() / 6;
		for (int i = 0; i < 6; ++i) {
			int gx = c.left() + i * g_step_w;
			int gw = (i == 5) ? (c.right() - gx + 1) : g_step_w;
			p.fillRect(gx, gray_y, gw, gray_h, gray_steps[i]);
		}

		// 5. Reticle / Crosshair in center
		int cx = c.center().x();
		int cy = c.center().y();
		p.setPen(QPen(QColor("#8B7BFF"), 2));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(QPoint(cx, cy), 36, 36);
		p.drawEllipse(QPoint(cx, cy), 72, 72);
		p.drawLine(cx - 90, cy, cx + 90, cy);
		p.drawLine(cx, cy - 90, cx, cy + 90);

		// 6. Professional Live HUD Overlay Box inside the canvas
		int hud_w = std::min(520, c.width() - 32);
		int hud_h = 76;
		int hud_x = c.center().x() - hud_w / 2;
		int hud_y = c.bottom() - hud_h - 14;
		QRect hud_rect(hud_x, hud_y, hud_w, hud_h);

		p.setPen(QPen(QColor("#35D5A1"), 1));
		p.setBrush(QColor(13, 16, 23, 235));
		p.drawRoundedRect(hud_rect, 8, 8);

		QFont font_bold("Segoe UI", 11, QFont::Bold);
		p.setFont(font_bold);
		p.setPen(QColor("#FFFFFF"));
		p.drawText(QRect(hud_rect.left() + 16, hud_rect.top() + 8, hud_rect.width() - 32, 22),
			Qt::AlignLeft | Qt::AlignVCenter,
			QString("● D3D11 LIVE SWAPCHAIN • 1920x1080 @ 60 FPS • KLATKA: #%1").arg(m_frame_number));

		QFont font_mono("Consolas", 10, QFont::Normal);
		p.setFont(font_mono);
		p.setPen(QColor("#35D5A1"));
		p.drawText(QRect(hud_rect.left() + 16, hud_rect.top() + 30, hud_rect.width() - 32, 20),
			Qt::AlignLeft | Qt::AlignVCenter,
			QString("CZAS: %1  |  SCAN: %2%  |  ENKODER: AMD AMF AV1")
				.arg(m_timestamp_str)
				.arg(int(m_sweep_phase * 100)));

		QFont font_small("Segoe UI", 9, QFont::Bold);
		p.setFont(font_small);
		p.setPen(QColor("#C3BBFF"));
		p.drawText(QRect(hud_rect.left() + 16, hud_rect.top() + 50, hud_rect.width() - 32, 20),
			Qt::AlignLeft | Qt::AlignVCenter,
			QString("DYNAMIC LIVE PREVIEW VERIFICATION • 60s BUFFER ACTIVE"));

		p.restore();
	}

private:
	int m_frame_number = 1420;
	float m_sweep_phase = 0.25f;
	QString m_timestamp_str = "00:42:18.450";
};

} // namespace playtape::frontend
