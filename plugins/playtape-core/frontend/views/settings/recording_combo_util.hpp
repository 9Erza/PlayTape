#pragma once

// QA-09b: shared by the recording page sources.

#include <QComboBox>
#include <QString>
#include <QVariant>

namespace playtape::frontend {

// Selects the entry holding `data`; adds it with `label` first when the list does not offer it.
inline void select_or_add(QComboBox *combo, const QVariant &data, const QString &label)
{
	int index = combo->findData(data);
	if (index < 0) {
		combo->addItem(label, data);
		index = combo->count() - 1;
	}
	combo->setCurrentIndex(index);
}

} // namespace playtape::frontend
