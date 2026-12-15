#pragma once

// APP-04: a pill switch. To keyboard and screen readers it is a checkable button.

#include "workspace_theme.hpp"

#include <QAbstractButton>
#include <QPainter>

namespace playtape::frontend {

class ToggleSwitch final : public QAbstractButton {
public:
	explicit ToggleSwitch(QWidget *parent = nullptr) : QAbstractButton(parent)
	{
		setCheckable(true);
		setFocusPolicy(Qt::TabFocus);
		setCursor(Qt::PointingHandCursor);
		setFixedSize(40, 22);
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setOpacity(isEnabled() ? 1.0 : 0.45);
		p.setPen(hasFocus() ? QPen(theme_color("@accent@"), 1) : QPen(Qt::NoPen));
		p.setBrush(theme_color(isChecked() ? "@accentStrong@" : "@control@"));
		p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10.5, 10.5);
		p.setPen(Qt::NoPen);
		p.setBrush(isChecked() ? QColor(Qt::white) : theme_color("@textSecondary@"));
		p.drawEllipse(QRectF(isChecked() ? 21 : 3, 3, 16, 16));
	}
};

} // namespace playtape::frontend
