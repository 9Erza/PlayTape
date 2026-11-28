#include "frontend/views/project_links_footer.hpp"

#include "core/playtape_version.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"

#include <QAction>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QUrl>

namespace playtape::frontend {

ProjectLinksFooter::ProjectLinksFooter(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeProjectFooter");
	auto *row = new QHBoxLayout(this);
	row->setContentsMargins(2, 8, 1, 0);
	row->setSpacing(2);

	auto *version = new QLabel(QStringLiteral("v%1").arg(playtape::version()), this);
	version->setObjectName("PlayTapeFooterVersion");
	row->addWidget(version, 1);

	auto *more = new QToolButton(this);
	m_menu = new QMenu(more);
	m_menu->setObjectName("PlayTapeProjectLinksMenu");
	const auto add_link = [this](const QString &label, const QUrl &url, const QIcon &icon = {}) {
		auto *action = m_menu->addAction(icon, label);
		action->setData(url);
		connect(action, &QAction::triggered, this, [url]() { QDesktopServices::openUrl(url); });
		return action;
	};

	add_link(QStringLiteral("erza.studio"), QUrl(QStringLiteral("https://erza.studio/")));
	auto *repository = add_link(tr_text("PlayTape.ProjectLinks.Repository", "Repozytorium projektu"),
				    QUrl(QStringLiteral("https://github.com/9Erza/PlayTape")),
				    QIcon(QStringLiteral(":/playtape/theme/github.png")));
	add_link(tr_text("PlayTape.ProjectLinks.Profile", "9Erza na GitHubie"),
		 QUrl(QStringLiteral("https://github.com/9Erza")));
	m_menu->addSeparator();
	auto *support = add_link(tr_text("PlayTape.ProjectLinks.Support", "Wesprzyj projekt"),
				 QUrl(QStringLiteral("https://buymeacoffee.com/9erza")),
				 QIcon(QStringLiteral(":/playtape/theme/buymeacoffee.png")));
	m_menu->addAction(tr_text("PlayTape.About.Title", "O programie PlayTape"), this, &ProjectLinksFooter::about_requested);

	const auto add_icon = [this, row](QAction *action, const char *name, const QString &description) {
		auto *button = new QToolButton(this);
		button->setDefaultAction(action);
		button->setObjectName(QString::fromLatin1(name));
		button->setToolTip(description);
		button->setAccessibleName(description);
		button->setCursor(Qt::PointingHandCursor);
		button->setFixedSize(27, 30);
		button->setIconSize(QSize(16, 16));
		row->addWidget(button);
		return button;
	};
	auto *repository_button = add_icon(repository, "PlayTapeFooterRepository", tr_text("PlayTape.ProjectLinks.RepositoryTip", "Repozytorium PlayTape na GitHubie"));
	auto *support_button = add_icon(support, "PlayTapeFooterSupport", tr_text("PlayTape.ProjectLinks.SupportTip", "Wesprzyj PlayTape przez Buy Me a Coffee"));

	const QString menu_label = tr_text("PlayTape.ProjectLinks.Menu", "PlayTape i linki projektu");
	more->setToolTip(menu_label);
	more->setAccessibleName(menu_label);
	more->setObjectName("PlayTapeFooterMore");
	more->setCursor(Qt::PointingHandCursor);
	more->setFixedSize(24, 30);
	more->setIcon(IconHelper::chevron_up_icon(13, QColor("#BEB4CC")));
	more->setIconSize(QSize(13, 13));
	more->setMenu(m_menu);
	more->setPopupMode(QToolButton::InstantPopup);
	row->addWidget(more);
	QWidget::setTabOrder(repository_button, support_button);
	QWidget::setTabOrder(support_button, more);
}

} // namespace playtape::frontend
