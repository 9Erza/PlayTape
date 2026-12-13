#include "clip_list_row.hpp"
#include "clip_cover.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"

#include <QAction>
#include <QCheckBox>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

namespace playtape::frontend {

namespace {

struct RowButtonSpec {
	const char *object;
	QIcon icon;
	QString tooltip;
	const char *css_class = nullptr;
	QString text;
};

QPushButton *make_row_button(QWidget *parent, const RowButtonSpec &spec)
{
	auto *btn = new QPushButton(spec.text, parent);
	btn->setObjectName(spec.object);
	btn->setIcon(spec.icon);
	if (spec.css_class) btn->setProperty("class", spec.css_class);
	btn->setToolTip(spec.tooltip);
	btn->setAccessibleName(spec.tooltip);
	btn->setCursor(Qt::PointingHandCursor);
	return btn;
}

} // namespace


ClipListRowWidget::ClipListRowWidget(const core::ClipMetadata &metadata, QWidget *parent)
	: ClipItemWidget(parent)
	, m_meta(metadata)
{
	setObjectName("PlayTapeClipListRow");
	setFocusPolicy(Qt::StrongFocus);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(74);

	setup_ui();
	refresh_display();
	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &) { on_more_menu_requested(); });
	setToolTip(tr_text("PlayTape.Clips.CardHint", "Dwuklik: odtwórz • Przeciągnij: wyślij plik do Discorda lub folderu"));
}

void ClipListRowWidget::setup_ui()
{
	auto *layout = new QHBoxLayout(this);
	layout->setContentsMargins(10, 8, 10, 8);
	layout->setSpacing(12);

	m_select_check = new QCheckBox(this);
	m_select_check->setObjectName("PlayTapeClipSelect");
	m_select_check->setToolTip(tr_text("PlayTape.Clips.SelectOne", "Zaznacz ten klip do akcji zbiorczych"));
	m_select_check->setVisible(false);
	connect(m_select_check, &QCheckBox::toggled, this, &ClipListRowWidget::on_selection_check_toggled);
	layout->addWidget(m_select_check, 0, Qt::AlignVCenter);

	m_thumb = new ClipCover(this);
	m_thumb->setObjectName("PlayTapeClipListThumb");
	m_thumb->setFixedSize(104, 58);
	m_thumb->setCursor(Qt::PointingHandCursor);
	m_thumb->installEventFilter(this);
	layout->addWidget(m_thumb, 0, Qt::AlignVCenter);

	auto *texts = new QVBoxLayout();
	texts->setSpacing(2);
	m_title = new QLabel(this);
	m_title->setProperty("class", "PlayTapeListTitle");
	m_title->setTextFormat(Qt::PlainText);
	m_title->setCursor(Qt::PointingHandCursor);
	m_title->installEventFilter(this);
	texts->addWidget(m_title);
	m_meta_lbl = new QLabel(this);
	m_meta_lbl->setProperty("class", "PlayTapeRecentMeta");
	m_meta_lbl->setTextFormat(Qt::PlainText);
	texts->addWidget(m_meta_lbl);
	layout->addLayout(texts, 1);

	m_smart_badge = new QLabel(this);
	m_smart_badge->setProperty("class", "PlayTapeClipBadgeSmart");
	m_smart_badge->setVisible(false);
	layout->addWidget(m_smart_badge, 0, Qt::AlignVCenter);

	m_missing_badge = new QLabel(tr_text("PlayTape.Clips.BadgeMissing", "Brak pliku"), this);
	m_missing_badge->setObjectName("PlayTapeClipMissing");
	m_missing_badge->setVisible(false);
	layout->addWidget(m_missing_badge, 0, Qt::AlignVCenter);

	m_duration_badge = new QLabel(this);
	m_duration_badge->setProperty("class", "PlayTapeClipBadgeDuration");
	layout->addWidget(m_duration_badge, 0, Qt::AlignVCenter);

	m_fav_btn = make_row_button(this, {"PlayTapeClipFav", IconHelper::star_icon(false, 14, QColor("#8B87AD")),
		tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych")});
	m_fav_btn->setFixedSize(26, 26);
	connect(m_fav_btn, &QPushButton::clicked, this, &ClipListRowWidget::on_favorite_clicked);
	layout->addWidget(m_fav_btn, 0, Qt::AlignVCenter);

	m_play_btn = make_row_button(this, {"PlayTapeClipListPlay", IconHelper::play_icon(14, QColor("#B79CFF")),
		tr_text("PlayTape.Clips.Play", "Odtwórz"), "PlayTapeClipAction"});
	m_play_btn->setFixedSize(34, 30);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipListRowWidget::on_play_clicked);
	layout->addWidget(m_play_btn, 0, Qt::AlignVCenter);

	m_edit_btn = make_row_button(this, {"PlayTapeClipListEdit", IconHelper::scissors_icon(12, QColor("#F3F1FF")),
		tr_text("PlayTape.Clips.Edit", "Edytuj"), "PlayTapeClipAction", tr_text("PlayTape.Clips.Edit", "Edytuj")});
	m_edit_btn->setFixedHeight(30);
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipListRowWidget::on_edit_clicked);
	layout->addWidget(m_edit_btn, 0, Qt::AlignVCenter);

	m_menu_btn = make_row_button(this, {"PlayTapeClipListMenu", IconHelper::more_vert_icon(14, QColor("#8F8AB0")),
		tr_text("PlayTape.Clips.MoreOptions", "Więcej opcji..."), "PlayTapeClipAction"});
	m_menu_btn->setFixedSize(32, 30);
	connect(m_menu_btn, &QPushButton::clicked, this, &ClipListRowWidget::on_more_menu_requested);
	layout->addWidget(m_menu_btn, 0, Qt::AlignVCenter);
}

void ClipListRowWidget::refresh_display()
{
	const QString title = QString::fromStdString(m_meta.display_title.empty() ? m_meta.file_name : m_meta.display_title);
	m_title->setText(title);
	m_title->setToolTip(title);

	QStringList meta_parts;
	const QString game = m_meta.game_name.empty() ? tr_text("PlayTape.Clips.OtherGame", "Inne nagrania")
						       : QString::fromStdString(m_meta.game_name);
	meta_parts << game << QString::fromStdString(m_meta.formatted_date()) << QString::fromStdString(m_meta.formatted_size());
	if (!m_meta.audio_tracks_badge().empty()) meta_parts << QString::fromStdString(m_meta.audio_tracks_badge());
	m_meta_lbl->setText(meta_parts.join(" \u2022 "));

	update_badges();
	update_favorite_button();

	const QString thumb = QString::fromStdString(m_meta.thumbnail_path);
	QPixmap pm;
	if (!thumb.isEmpty() && pm.load(thumb)) {
		m_thumb->setPixmap(pm);
	} else {
		m_thumb->setPixmap(QPixmap());
	}
}

void ClipListRowWidget::update_badges()
{
	m_duration_badge->setText(QString::fromStdString(m_meta.formatted_duration()));
	m_duration_badge->setVisible(m_meta.duration_seconds > 0.0);
	m_missing_badge->setVisible(m_meta.is_missing);
	m_play_btn->setEnabled(!m_meta.is_missing);
	m_edit_btn->setEnabled(!m_meta.is_missing);
	m_smart_badge->setVisible(m_meta.is_smart_clip && !m_meta.is_missing);
	if (m_meta.is_smart_clip) {
		m_smart_badge->setText(m_meta.smart_event_type.empty()
					       ? QStringLiteral("SMART")
					       : QString::fromStdString(m_meta.smart_event_type));
		m_smart_badge->setToolTip(QString::fromStdString(m_meta.smart_event_description));
	}
}

void ClipListRowWidget::update_favorite_button()
{
	m_fav_btn->setIcon(IconHelper::star_icon(m_meta.is_favorite, 14,
					  m_meta.is_favorite ? QColor("#F5B544") : QColor("#8B87AD")));
	m_fav_btn->setProperty("favorite", m_meta.is_favorite);
	m_fav_btn->style()->unpolish(m_fav_btn);
	m_fav_btn->style()->polish(m_fav_btn);
	m_fav_btn->setToolTip(m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
						 : tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));
}

void ClipListRowWidget::update_thumbnail(const QString &thumb_path)
{
	m_meta.thumbnail_path = thumb_path.toStdString();
	QPixmap pm;
	if (pm.load(thumb_path)) m_thumb->setPixmap(pm);
}

void ClipListRowWidget::set_selection_mode(bool enabled)
{
	if (m_selection_mode == enabled) return;
	m_selection_mode = enabled;
	if (m_select_check) m_select_check->setVisible(enabled);
	if (!enabled) set_selected(false);
}

void ClipListRowWidget::set_selected(bool selected)
{
	m_selected = selected;
	if (m_select_check) {
		const QSignalBlocker blocker(m_select_check);
		m_select_check->setChecked(selected);
	}
	setProperty("clipSelected", selected);
	style()->unpolish(this);
	style()->polish(this);
	update();
}

void ClipListRowWidget::on_selection_check_toggled(bool selected)
{
	m_selected = selected;
	setProperty("clipSelected", selected);
	style()->unpolish(this);
	style()->polish(this);
	update();
	emit selection_toggled(QString::fromStdString(m_meta.id), selected);
}

void ClipListRowWidget::on_play_clicked()
{
	if (!m_meta.is_missing) emit play_requested(QString::fromStdString(m_meta.file_path));
}

void ClipListRowWidget::on_edit_clicked()
{
	if (!m_meta.is_missing) emit edit_requested(QString::fromStdString(m_meta.file_path));
}

void ClipListRowWidget::on_favorite_clicked()
{
	m_meta.is_favorite = !m_meta.is_favorite;
	refresh_display();
	emit favorite_toggled(QString::fromStdString(m_meta.id), m_meta.is_favorite);
}

void ClipListRowWidget::on_more_menu_requested()
{
	QMenu menu(this);
	const QString path = QString::fromStdString(m_meta.file_path);

	auto *act_copy_file =
		menu.addAction(tr_text("PlayTape.Clips.CopyFile", "Kopiuj plik (wklej w Discordzie lub folderze)"));
	act_copy_file->setEnabled(!m_meta.is_missing);
	connect(act_copy_file, &QAction::triggered, this, [this, path]() { emit copy_file_requested(path); });
	auto *act_folder = menu.addAction(tr_text("PlayTape.Clips.ShowInFolder", "Pokaż w folderze"));
	connect(act_folder, &QAction::triggered, this, [this, path]() { emit show_in_folder_requested(path); });
	auto *act_ext_play = menu.addAction(tr_text("PlayTape.Clips.OpenExternal", "Odtwórz w odtwarzaczu systemowym"));
	act_ext_play->setEnabled(!m_meta.is_missing);
	connect(act_ext_play, &QAction::triggered, this, [path]() {
		QDesktopServices::openUrl(QUrl::fromLocalFile(path));
	});
	menu.addSeparator();
	auto *act_rename = menu.addAction(tr_text("PlayTape.Clips.Rename", "Zmień nazwę wyświetlaną..."));
	connect(act_rename, &QAction::triggered, this, [this]() {
		emit rename_requested(QString::fromStdString(m_meta.id));
	});
	auto *act_fav = menu.addAction(m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
								  : tr_text("PlayTape.Clips.Favorite", "Oznacz jako ulubione"));
	connect(act_fav, &QAction::triggered, this, [this](bool) { on_favorite_clicked(); });
	auto *act_copy = menu.addAction(tr_text("PlayTape.Clips.CopyPath", "Kopiuj ścieżkę pliku"));
	connect(act_copy, &QAction::triggered, this, [this, path]() { emit copy_path_requested(path); });
	menu.addSeparator();
	auto *act_del = menu.addAction(tr_text("PlayTape.Clips.Delete", "Przenieś do Kosza..."));
	connect(act_del, &QAction::triggered, this, [this]() {
		emit delete_requested(QString::fromStdString(m_meta.id));
	});

	const QPoint position = m_menu_btn->hasFocus() && !rect().contains(mapFromGlobal(QCursor::pos()))
		? m_menu_btn->mapToGlobal(QPoint(0, m_menu_btn->height())) : QCursor::pos();
	menu.exec(position);
}

bool ClipListRowWidget::handle_row_press(const QMouseEvent *event)
{
	setFocus(Qt::MouseFocusReason);
	const bool select = m_selection_mode || (event->modifiers() & Qt::ControlModifier);
	if (select) {
		set_selected(!m_selected);
		emit selection_toggled(QString::fromStdString(m_meta.id), m_selected);
	} else if (!m_meta.is_missing) {
		emit play_requested(QString::fromStdString(m_meta.file_path));
	}
	return true;
}

bool ClipListRowWidget::eventFilter(QObject *watched, QEvent *event)
{
	if (event->type() != QEvent::MouseButtonPress) return QFrame::eventFilter(watched, event);
	const QObject *targets[] = {m_thumb, m_title};
	const bool on_press_target = std::find(std::begin(targets), std::end(targets), watched) != std::end(targets);
	if (!on_press_target) return QFrame::eventFilter(watched, event);
	const auto *press = static_cast<QMouseEvent *>(event);
	if (press->button() != Qt::LeftButton) return QFrame::eventFilter(watched, event);
	return handle_row_press(press);
}

void ClipListRowWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		setFocus(Qt::MouseFocusReason);
		if (m_selection_mode || (event->modifiers() & Qt::ControlModifier)) {
			set_selected(!m_selected);
			emit selection_toggled(QString::fromStdString(m_meta.id), m_selected);
			event->accept();
			return;
		}
	}
	QFrame::mousePressEvent(event);
}

void ClipListRowWidget::keyPressEvent(QKeyEvent *event)
{
	static const Qt::Key activate_keys[] = {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space};
	const bool activate = std::find(std::begin(activate_keys), std::end(activate_keys), event->key()) !=
			  std::end(activate_keys);
	if (activate && !m_meta.is_missing) {
		emit play_requested(QString::fromStdString(m_meta.file_path));
		event->accept();
		return;
	}
	QFrame::keyPressEvent(event);
}

} // namespace playtape::frontend
