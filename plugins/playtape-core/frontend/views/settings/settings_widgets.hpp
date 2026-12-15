#pragma once

// APP-05: the two building blocks every settings page shares - a switch row and a two-column body.

#include "frontend/workspace_theme.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QPainter>
#include <QResizeEvent>
#include <QStyleOptionButton>
#include <QVBoxLayout>

namespace playtape::frontend {

// A check box drawn as a row: the text on the left, a pill switch on the right. It stays a QCheckBox for
// the settings code, tests and screen readers.
class ToggleCheck final : public QCheckBox {
public:
	using QCheckBox::QCheckBox;

	QSize sizeHint() const override
	{
		return {fontMetrics().horizontalAdvance(text()) + kPillWidth + 16, 30};
	}
	QSize minimumSizeHint() const override { return {kPillWidth + 40, 30}; }

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setOpacity(isEnabled() ? 1.0 : 0.45);
		p.setPen(theme_color("@text@"));
		const QRect text_rect(0, 0, width() - kPillWidth - 12, height());
		p.drawText(text_rect, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, text());

		const QRectF pill(width() - kPillWidth, (height() - 22) / 2.0, kPillWidth, 22);
		p.setPen(QPen(theme_color(hasFocus() ? "@accent@" : isChecked() ? "@accentStrong@" : "@strokeHover@"), 1));
		p.setBrush(theme_color(isChecked() ? "@accentStrong@" : "@control@"));
		p.drawRoundedRect(pill.adjusted(0.5, 0.5, -0.5, -0.5), 10.5, 10.5);
		p.setPen(Qt::NoPen);
		p.setBrush(isChecked() ? QColor(Qt::white) : theme_color("@textSecondary@"));
		p.drawEllipse(QRectF(pill.left() + (isChecked() ? 21 : 3), pill.top() + 3, 16, 16));
	}

private:
	static constexpr int kPillWidth = 40;
};

// Two columns of cards that fall back to one in a narrow window.
class TwoColumns final : public QWidget {
public:
	explicit TwoColumns(QWidget *parent = nullptr) : QWidget(parent)
	{
		m_grid = new QGridLayout(this);
		m_grid->setContentsMargins(0, 0, 0, 0);
		m_grid->setSpacing(16);
		m_grid->setColumnStretch(0, 1);
		m_grid->setColumnStretch(1, 1);
		for (QWidget **slot : {&m_left, &m_right}) {
			*slot = new QWidget(this);
			auto *layout = new QVBoxLayout(*slot);
			layout->setContentsMargins(0, 0, 0, 0);
			layout->setSpacing(16);
			layout->addStretch(1);
		}
		place(true);
	}

	// Cards go above the stretch each column ends with.
	void add_left(QWidget *card) { add(m_left, card); }
	void add_right(QWidget *card) { add(m_right, card); }

	// The width follows the window, not the cards, or two columns would force the wide layout in a narrow window.
	QSize minimumSizeHint() const override { return {0, QWidget::minimumSizeHint().height()}; }

protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		const bool wide = event->size().width() >= kWideFrom;
		if (wide != m_wide) place(wide);
	}

private:
	static constexpr int kWideFrom = 820;

	static void add(QWidget *column, QWidget *card)
	{
		// shortcut: boxes shrink to a 12-character minimum so two columns fit; list entries show in full.
		for (auto *combo : card->findChildren<QComboBox *>()) {
			combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
			combo->setMinimumContentsLength(12);
		}
		auto *layout = static_cast<QVBoxLayout *>(column->layout());
		layout->insertWidget(layout->count() - 1, card);
	}

	void place(bool wide)
	{
		m_wide = wide;
		m_grid->addWidget(m_left, 0, 0);
		m_grid->addWidget(m_right, wide ? 0 : 1, wide ? 1 : 0);
		m_grid->setColumnStretch(1, wide ? 1 : 0);
	}

	QGridLayout *m_grid = nullptr;
	QWidget *m_left = nullptr;
	QWidget *m_right = nullptr;
	bool m_wide = true;
};

} // namespace playtape::frontend
