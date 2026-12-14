#pragma once

// A hotkey drawn as key caps: "Shift+F8" becomes [Shift] [F8]. Always fed the configured combination.

#include <QHBoxLayout>
#include <QLabel>
#include <QString>
#include <QWidget>

namespace playtape::frontend {

class Keycaps final : public QWidget {
public:
	explicit Keycaps(QWidget *parent = nullptr) : QWidget(parent)
	{
		auto *row = new QHBoxLayout(this);
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(4);
	}

	void set_combo(const QString &combo)
	{
		if (combo == m_combo) return;
		m_combo = combo;
		while (QLayoutItem *item = layout()->takeAt(0)) {
			delete item->widget();
			delete item;
		}
		for (const QString &key : combo.split(QLatin1Char('+'), Qt::SkipEmptyParts)) {
			auto *cap = new QLabel(key, this);
			cap->setProperty("class", "ptKeycap");
			cap->setAlignment(Qt::AlignCenter);
			layout()->addWidget(cap);
		}
		setAccessibleName(combo);
		setVisible(!combo.isEmpty());
	}

private:
	QString m_combo;
};

} // namespace playtape::frontend
