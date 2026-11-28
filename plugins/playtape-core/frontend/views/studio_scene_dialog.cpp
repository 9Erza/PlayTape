#include "studio_scene_dialog.hpp"

#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

namespace playtape::frontend {

StudioSceneDialog::StudioSceneDialog(Action action, const QString &scene_name, QWidget *parent,
				     NameValidator validate_name)
	: QDialog(parent), m_validate_name(std::move(validate_name))
{
	const bool removing = action == Action::Remove;
	QString title;
	QString body;
	QString button;
	switch (action) {
	case Action::Create:
		title = tr_text("PlayTape.Studio.CreateSceneTitle", "Nowa scena");
		button = tr_text("PlayTape.Studio.CreateSceneAction", "Utwórz scenę");
		break;
	case Action::Rename:
		title = tr_text("PlayTape.Studio.RenameSceneTitle", "Zmień nazwę sceny");
		button = tr_text("PlayTape.Studio.RenameSceneAction", "Zapisz nazwę");
		break;
	case Action::Remove:
		title = tr_text("PlayTape.Studio.RemoveSceneTitle", "Usunąć scenę?");
		body = tr_text("PlayTape.Studio.RemoveSceneDescription",
			       "Scena „%1” zostanie usunięta z tej kolekcji.").arg(scene_name);
		button = tr_text("PlayTape.Studio.RemoveSceneAction", "Usuń scenę");
		break;
	}

	setObjectName("PlayTapeStudioSceneDialog");
	setWindowTitle(title);
	setWindowIcon(qApp->windowIcon());
	setWindowFlag(Qt::WindowContextHelpButtonHint, false);
	setStyleSheet(get_workspace_stylesheet());
	setFixedWidth(440);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(24, 22, 24, 22);
	layout->setSpacing(12);
	auto *heading = new QLabel(title, this);
	heading->setObjectName("PlayTapeStudioSceneHeading");
	layout->addWidget(heading);

	if (removing) {
		auto *detail = new QLabel(body, this);
		detail->setTextFormat(Qt::PlainText);
		detail->setWordWrap(true);
		layout->addWidget(detail);
	} else {
		m_name = new QLineEdit(scene_name, this);
		auto *label = new QLabel(tr_text("PlayTape.Studio.SceneNameField", "Nazwa sceny"), this);
		label->setBuddy(m_name);
		m_name->setAccessibleName(label->text());
		layout->addWidget(label);
		layout->addWidget(m_name);
		m_error = new QLabel(this);
		m_error->setObjectName("PlayTapeStudioSceneError");
		m_error->setWordWrap(true);
		m_error->hide();
		layout->addWidget(m_error);
		connect(m_name, &QLineEdit::textEdited, m_error, &QLabel::hide);
	}

	layout->addSpacing(4);
	auto *actions = new QHBoxLayout();
	actions->setSpacing(8);
	actions->addStretch();
	auto *cancel = new QPushButton(tr_text("PlayTape.Studio.SceneCancel", "Anuluj"), this);
	cancel->setProperty("class", "PlayTapeSecondaryBtn");
	cancel->setAutoDefault(false);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	actions->addWidget(cancel);
	auto *confirm = new QPushButton(button, this);
	confirm->setProperty("class", removing ? "PlayTapeDangerBtn" : "PlayTapePrimaryBtn");
	confirm->setAutoDefault(false);
	connect(confirm, &QPushButton::clicked, this, &StudioSceneDialog::accept);
	actions->addWidget(confirm);
	layout->addLayout(actions);

	if (m_name) {
		confirm->setDefault(true);
		m_name->setFocus();
		m_name->selectAll();
	} else {
		cancel->setDefault(true);
		cancel->setFocus();
	}
}

QString StudioSceneDialog::scene_name() const
{
	return m_name ? m_name->text().trimmed() : QString();
}

void StudioSceneDialog::accept()
{
	if (m_name) {
		const auto name = scene_name();
		const auto error = name.isEmpty()
			? tr_text("PlayTape.Studio.SceneEmptyName", "Wpisz nazwę sceny.")
			: m_validate_name ? m_validate_name(name) : QString();
		if (!error.isEmpty()) {
			m_error->setText(error);
			m_error->show();
			m_name->setFocus();
			return;
		}
	}
	QDialog::accept();
}

} // namespace playtape::frontend
