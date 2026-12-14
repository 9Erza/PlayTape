#include "clip_item_widget.hpp"

#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "workspace_theme.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDrag>
#include <QFile>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QStyle>
#include <QUrl>

namespace playtape::frontend {

ClipItemWidget::ClipItemWidget(const core::ClipMetadata &metadata, QWidget *parent) : QFrame(parent), m_meta(metadata)
{
	setFocusPolicy(Qt::StrongFocus); // AP-04: keyboard-focusable (focus ring in QSS)
	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QWidget::customContextMenuRequested, this, &ClipItemWidget::show_menu);
	setToolTip(tr_text("PlayTape.Clips.CardHint", "Dwuklik: odtwórz • Przeciągnij: wyślij plik do Discorda lub folderu"));
}

QString ClipItemWidget::title() const
{
	return QString::fromStdString(m_meta.display_title.empty() ? m_meta.file_name : m_meta.display_title);
}

QCheckBox *ClipItemWidget::make_select_check(QWidget *parent)
{
	m_select_check = new QCheckBox(parent);
	m_select_check->setObjectName("PlayTapeClipSelect");
	m_select_check->setToolTip(tr_text("PlayTape.Clips.SelectOne", "Zaznacz ten klip do akcji zbiorczych"));
	m_select_check->setAccessibleName(m_select_check->toolTip());
	m_select_check->setVisible(false);
	connect(m_select_check, &QCheckBox::toggled, this, [this](bool selected) {
		apply_selected_look(selected);
		emit selection_toggled(QString::fromStdString(m_meta.id), selected);
	});
	return m_select_check;
}

void ClipItemWidget::set_selection_mode(bool enabled)
{
	if (m_selection_mode == enabled) return;
	m_selection_mode = enabled;
	if (m_select_check) m_select_check->setVisible(enabled);
	if (!enabled) set_selected(false);
}

void ClipItemWidget::set_selected(bool selected)
{
	if (m_select_check) {
		const QSignalBlocker blocker(m_select_check);
		m_select_check->setChecked(selected);
	}
	apply_selected_look(selected);
}

void ClipItemWidget::apply_selected_look(bool selected)
{
	m_selected = selected;
	setProperty("clipSelected", selected);
	// Child selectors depend on the property too, so they are polished with it.
	for (QWidget *widget : findChildren<QWidget *>()) {
		widget->style()->unpolish(widget);
		widget->style()->polish(widget);
	}
	style()->unpolish(this);
	style()->polish(this);
	update();
}

void ClipItemWidget::toggle_favorite()
{
	m_meta.is_favorite = !m_meta.is_favorite;
	refresh_display();
	emit favorite_toggled(QString::fromStdString(m_meta.id), m_meta.is_favorite);
}

void ClipItemWidget::play()
{
	if (!m_meta.is_missing) emit play_requested(path());
}

QMenu *ClipItemWidget::build_menu(QWidget *parent)
{
	auto *menu = new QMenu(parent);
	const QColor ink = theme_color("@textSecondary@");
	const auto add = [menu](const char *name, const QIcon &icon, const QString &text) {
		QAction *action = menu->addAction(icon, text);
		action->setObjectName(name);
		return action;
	};
	const QString clip = QString::fromStdString(m_meta.id);

	QAction *play_action = add("PlayTapeClipMenuPlay", IconHelper::play_icon(16, ink), tr_text("PlayTape.Clips.Play", "Odtwórz"));
	play_action->setShortcut(Qt::Key_Return);
	connect(play_action, &QAction::triggered, this, &ClipItemWidget::play);
	QAction *edit_action =
		add("PlayTapeClipMenuEdit", IconHelper::scissors_icon(16, ink), tr_text("PlayTape.Clips.TrimInEditor", "Przytnij w edytorze"));
	connect(edit_action, &QAction::triggered, this, [this] { emit edit_requested(path()); });
	QAction *copy_file = add("PlayTapeClipMenuCopyFile", IconHelper::copy_icon(16, ink),
				 tr_text("PlayTape.Clips.CopyFile", "Kopiuj plik (wklej w Discordzie lub folderze)"));
	connect(copy_file, &QAction::triggered, this, [this] { emit copy_file_requested(path()); });
	QAction *folder =
		add("PlayTapeClipMenuFolder", IconHelper::folder_icon(16, ink), tr_text("PlayTape.Clips.ShowInFolder", "Pokaż w folderze"));
	connect(folder, &QAction::triggered, this, [this] { emit show_in_folder_requested(path()); });
	QAction *external = add("PlayTapeClipMenuExternal", IconHelper::external_icon(16, ink),
				tr_text("PlayTape.Clips.OpenExternal", "Odtwórz w odtwarzaczu systemowym"));
	connect(external, &QAction::triggered, this, [file = path()] { QDesktopServices::openUrl(QUrl::fromLocalFile(file)); });
	menu->addSeparator();

	QAction *rename =
		add("PlayTapeClipMenuRename", IconHelper::pencil_icon(16, ink), tr_text("PlayTape.Clips.Rename", "Zmień nazwę wyświetlaną..."));
	connect(rename, &QAction::triggered, this, [this, clip] { emit rename_requested(clip); });
	QAction *favorite = add("PlayTapeClipMenuFavorite", IconHelper::star_icon(m_meta.is_favorite, 16, ink),
				m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
						   : tr_text("PlayTape.Clips.Favorite", "Oznacz jako ulubione"));
	connect(favorite, &QAction::triggered, this, [this] { toggle_favorite(); });
	QAction *copy_path =
		add("PlayTapeClipMenuCopyPath", IconHelper::link_icon(16, ink), tr_text("PlayTape.Clips.CopyPath", "Kopiuj ścieżkę pliku"));
	connect(copy_path, &QAction::triggered, this, [this] { emit copy_path_requested(path()); });
	menu->addSeparator();

	QAction *remove = add("PlayTapeClipMenuDelete", IconHelper::trash_icon(16, theme_color("@danger@")),
			      tr_text("PlayTape.Clips.Delete", "Przenieś do Kosza..."));
	remove->setShortcut(Qt::Key_Delete);
	connect(remove, &QAction::triggered, this, [this, clip] { emit delete_requested(clip); });

	for (QAction *action : {play_action, edit_action, copy_file, external}) action->setEnabled(!m_meta.is_missing);
	return menu;
}

void ClipItemWidget::show_menu()
{
	// The handler of an action may rebuild the library and delete this widget with its menu.
	QMenu *menu = build_menu(window());
	menu->setAttribute(Qt::WA_DeleteOnClose);
	const bool mouse_over = rect().contains(mapFromGlobal(QCursor::pos()));
	menu->popup(mouse_over ? QCursor::pos() : mapToGlobal(rect().center()));
}

bool ClipItemWidget::selects(const QMouseEvent *event) const
{
	return m_selection_mode || (event->modifiers() & Qt::ControlModifier);
}

void ClipItemWidget::keyPressEvent(QKeyEvent *event)
{
	switch (event->key()) {
	case Qt::Key_Return:
	case Qt::Key_Enter:
	case Qt::Key_Space:
		play();
		break;
	case Qt::Key_Delete:
		emit delete_requested(QString::fromStdString(m_meta.id));
		break;
	default:
		QFrame::keyPressEvent(event);
		return;
	}
	event->accept();
}

void ClipItemWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton) {
		QFrame::mousePressEvent(event);
		return;
	}
	setFocus(Qt::MouseFocusReason);
	if (selects(event)) {
		set_selected(!m_selected);
		emit selection_toggled(QString::fromStdString(m_meta.id), m_selected);
		event->accept();
		return;
	}
	m_press_pos = event->position().toPoint();
	m_press_active = true;
	QFrame::mousePressEvent(event);
}

void ClipItemWidget::mouseMoveEvent(QMouseEvent *event)
{
	const bool dragging = m_press_active && (event->buttons() & Qt::LeftButton) &&
			      (event->position().toPoint() - m_press_pos).manhattanLength() >= QApplication::startDragDistance();
	if (!dragging) {
		QFrame::mouseMoveEvent(event);
		return;
	}
	m_press_active = false;
	if (path().isEmpty() || !QFile::exists(path())) return;
	auto *mime = new QMimeData();
	mime->setUrls({QUrl::fromLocalFile(path())});
	auto *drag = new QDrag(this);
	drag->setMimeData(mime);
	const QPixmap picture = drag_pixmap();
	if (!picture.isNull()) drag->setPixmap(picture.scaledToWidth(160, Qt::SmoothTransformation));
	drag->exec(Qt::CopyAction);
}

void ClipItemWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton) {
		QFrame::mouseDoubleClickEvent(event);
		return;
	}
	m_press_active = false;
	if (!selects(event)) play();
	event->accept();
}

} // namespace playtape::frontend
