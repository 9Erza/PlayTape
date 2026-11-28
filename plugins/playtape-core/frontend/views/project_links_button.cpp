#include "frontend/views/project_links_button.hpp"

#include "core/playtape_version.hpp"
#include "frontend/tr_text.hpp"

#include <QAction>
#include <QDesktopServices>
#include <QMenu>
#include <QUrl>

namespace playtape::frontend {

ProjectLinksButton::ProjectLinksButton(QWidget *parent) : QPushButton(parent)
{
	setObjectName("PlayTapeProjectLinksButton");
	setText(QStringLiteral("PlayTape %1").arg(playtape::version()));
	setAccessibleName(tr_text("PlayTape.ProjectLinks.Menu", "PlayTape i linki projektu"));
	setToolTip(tr_text("PlayTape.ProjectLinks.Menu", "PlayTape i linki projektu"));
	setCursor(Qt::PointingHandCursor);

	auto *links = new QMenu(this);
	links->setObjectName("PlayTapeProjectLinksMenu");
	const auto add_link = [links](const QString &label, const QUrl &url) {
		links->addAction(label)->setData(url);
	};
	connect(links, &QMenu::triggered, this, [](QAction *action) {
		const auto url = action->data().toUrl();
		if (url.isValid()) {
			QDesktopServices::openUrl(url);
		}
	});
	add_link(QStringLiteral("erza.studio"), QUrl(QStringLiteral("https://erza.studio/")));
	add_link(tr_text("PlayTape.ProjectLinks.Repository", "Repozytorium projektu"),
		 QUrl(QStringLiteral("https://github.com/9Erza/PlayTape")));
	add_link(tr_text("PlayTape.ProjectLinks.Profile", "9Erza na GitHubie"),
		 QUrl(QStringLiteral("https://github.com/9Erza")));
	links->addSeparator();
	add_link(tr_text("PlayTape.ProjectLinks.Support", "Wesprzyj projekt"),
		 QUrl(QStringLiteral("https://buymeacoffee.com/9erza")));
	links->addAction(tr_text("PlayTape.About.Title", "O programie PlayTape"), this,
			 &ProjectLinksButton::about_requested);
	setMenu(links);
}

} // namespace playtape::frontend
