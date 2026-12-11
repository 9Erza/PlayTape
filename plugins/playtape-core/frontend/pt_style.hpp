#pragma once

// UI-03a: widgets are styled by class in theme/playtape.qss, not by inline setStyleSheet().
// set_pt_class(widget, "ptPill ptPillOk") sets the (space separated) "class" property that the
// stylesheet matches with [class~="ptPill"], and re-polishes the widget only when the value changed,
// so it is cheap to call from a refresh function.

#include <QStyle>
#include <QVariant>
#include <QWidget>

namespace playtape::frontend {

inline void set_pt_class(QWidget *widget, const char *classes)
{
	if (!widget || widget->property("class").toString() == QLatin1String(classes)) {
		return;
	}
	widget->setProperty("class", QString::fromLatin1(classes));
	if (QStyle *style = widget->style()) {
		style->unpolish(widget);
		style->polish(widget);
	}
	widget->update();
}

} // namespace playtape::frontend
