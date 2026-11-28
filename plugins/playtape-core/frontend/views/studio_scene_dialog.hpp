#pragma once

#include <QDialog>

#include <functional>

class QLabel;
class QLineEdit;

namespace playtape::frontend {

class StudioSceneDialog : public QDialog {
public:
	enum class Action { Create, Rename, Remove };
	using NameValidator = std::function<QString(const QString &)>;

	StudioSceneDialog(Action action, const QString &scene_name, QWidget *parent,
			  NameValidator validate_name = {});
	QString scene_name() const;
	void accept() override;

private:
	NameValidator m_validate_name;
	QLineEdit *m_name = nullptr;
	QLabel *m_error = nullptr;
};

} // namespace playtape::frontend
