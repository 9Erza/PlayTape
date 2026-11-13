#pragma once

#include <QDialog>
#include <QLabel>
#include <QPushButton>

namespace playtape::frontend {

enum class NoSourcesAction {
	Cancel = 0,
	AddSource,
	OpenStudio,
	StartAnyway
};

class NoSourcesDialog : public QDialog {
	Q_OBJECT

public:
	explicit NoSourcesDialog(QWidget *parent = nullptr);
	~NoSourcesDialog() override = default;

	NoSourcesAction selected_action() const { return m_action; }

private:
	NoSourcesAction m_action = NoSourcesAction::Cancel;
};

} // namespace playtape::frontend
