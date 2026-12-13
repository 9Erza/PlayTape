#include "clip_card_widget.hpp"
#include "clip_cover.hpp"
#include "clip_preview_cache.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "game_icon_cache.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPixmap>
#include <QPainter>
#include <QLinearGradient>
#include <QFileInfo>
#include <QCursor>
#include <QAction>
#include <QCheckBox>
#include <QDesktopServices>
#include <QSignalBlocker>
#include <QStyle>
#include <QUrl>
#include <QApplication>
#include <QDrag>
#include <QFile>
#include <QMimeData>
#include <QMouseEvent>
#include <QKeyEvent>

#include <algorithm>

namespace playtape::frontend {

ClipCardWidget::ClipCardWidget(const core::ClipMetadata &metadata, QWidget *parent)
	: ClipItemWidget(parent)
	, m_meta(metadata)
{
	setObjectName("PlayTapeClipCard");
	setFocusPolicy(Qt::StrongFocus); // AP-04: keyboard-focusable card (focus ring in QSS)
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	setup_ui();
	set_card_width(270);
	refresh_display();
	// L-10: right-click anywhere on the card opens the same menu as the ⋮ button.
	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &) { on_more_menu_requested(); });
	setToolTip(tr_text("PlayTape.Clips.CardHint", "Dwuklik: odtwórz • Przeciągnij: wyślij plik do Discorda lub folderu"));
}

int ClipCardWidget::cover_height(int card_width)
{
	return qRound((card_width - 22) * 9.0 / 16.0);
}

void ClipCardWidget::set_card_width(int width)
{
	if (m_card_width == width) {
		return;
	}
	m_card_width = width;
	setFixedSize(sizeHint());
	const int media_height = cover_height(width);
	m_thumb_container->setFixedSize(width - 22, media_height);
	m_thumb_label->setFixedSize(width - 24, media_height - 2);
	update_display_title();
}

void ClipCardWidget::set_selection_mode(bool enabled)
{
	if (m_selection_mode == enabled) {
		return;
	}
	m_selection_mode = enabled;
	if (m_select_check) {
		m_select_check->setVisible(enabled);
	}
	if (!enabled) {
		set_selected(false);
	}
}

void ClipCardWidget::set_selected(bool selected)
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

void ClipCardWidget::on_selection_check_toggled(bool selected)
{
	m_selected = selected;
	setProperty("clipSelected", selected);
	style()->unpolish(this);
	style()->polish(this);
	update();
	emit selection_toggled(QString::fromStdString(m_meta.id), selected);
}

void ClipCardWidget::update_display_title()
{
	const QString title = QString::fromStdString(m_meta.display_title.empty() ? m_meta.file_name : m_meta.display_title);
	const QFontMetrics metrics(m_title_label->font());
	m_title_label->setText(metrics.elidedText(title, Qt::ElideRight, qMax(0, m_card_width - 24)));
	m_title_label->setToolTip(title);
}

void ClipCardWidget::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(10, 10, 10, 10);
	layout->setSpacing(6);

	// Thumbnail Container Frame
	m_thumb_container = new QFrame(this);
	m_thumb_container->setMouseTracking(true);
	m_thumb_container->installEventFilter(this);
	m_thumb_container->setObjectName("PlayTapeClipPoster");

	auto *thumb_layout = new QVBoxLayout(m_thumb_container);
	thumb_layout->setContentsMargins(1, 1, 1, 1);

	m_thumb_label = new ClipCover(m_thumb_container);
	m_thumb_label->setObjectName("PlayTapeClipArt");
	m_thumb_label->setMouseTracking(true);
	m_thumb_label->installEventFilter(this);
	m_thumb_label->setAlignment(Qt::AlignCenter);
	thumb_layout->addWidget(m_thumb_label);

	// Top overlay container inside thumbnail
	auto *top_overlay = new QHBoxLayout();
	top_overlay->setContentsMargins(6, 6, 6, 0);

	m_select_check = new QCheckBox(m_thumb_container);
	m_select_check->setObjectName("PlayTapeClipSelect");
	m_select_check->setToolTip(tr_text("PlayTape.Clips.SelectOne", "Zaznacz ten klip do akcji zbiorczych"));
	m_select_check->setVisible(false);
	connect(m_select_check, &QCheckBox::toggled, this, &ClipCardWidget::on_selection_check_toggled);
	top_overlay->addWidget(m_select_check);

	m_export_badge = new QLabel(tr_text("PlayTape.Clips.ExportBadge", "EKSPORT"), m_thumb_container);
	m_export_badge->setProperty("class", "PlayTapeClipBadgeExport");
	m_export_badge->setVisible(false);
	top_overlay->addWidget(m_export_badge);
	m_missing_badge = new QLabel(tr_text("PlayTape.Clips.BadgeMissing", "Brak pliku"), m_thumb_container);
	m_missing_badge->setObjectName("PlayTapeClipMissing");
	top_overlay->addWidget(m_missing_badge);

	m_smart_badge = new QLabel("⚡ SMART", m_thumb_container);
	m_smart_badge->setProperty("class", "PlayTapeClipBadgeSmart");
	m_smart_badge->setVisible(false);
	top_overlay->addWidget(m_smart_badge);

	top_overlay->addStretch(1);

	m_fav_btn = new QPushButton(m_thumb_container);
	m_fav_btn->setIcon(IconHelper::star_icon(false, 14, QColor("#8B87AD")));
	m_fav_btn->setFixedSize(26, 26);
	m_fav_btn->setCursor(Qt::PointingHandCursor);
	m_fav_btn->setToolTip(tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));
	m_fav_btn->setObjectName("PlayTapeClipFav");
	connect(m_fav_btn, &QPushButton::clicked, this, &ClipCardWidget::on_favorite_clicked);
	top_overlay->addWidget(m_fav_btn);

	// Bottom overlay container inside thumbnail
	auto *bottom_overlay = new QHBoxLayout();
	bottom_overlay->setContentsMargins(6, 0, 6, 6);

	m_codec_badge = new QLabel(m_thumb_container);
	m_codec_badge->setProperty("class", "PlayTapeClipBadgeCodec");
	bottom_overlay->addWidget(m_codec_badge);

	bottom_overlay->addStretch(1);

	m_duration_badge = new QLabel(m_thumb_container);
	m_duration_badge->setProperty("class", "PlayTapeClipBadgeDuration");
	bottom_overlay->addWidget(m_duration_badge);

	// Overlay parent placement
	auto *overlay_vbox = new QVBoxLayout(m_thumb_label);
	overlay_vbox->setContentsMargins(0, 0, 0, 0);
	overlay_vbox->addLayout(top_overlay);
	overlay_vbox->addStretch(1);
	overlay_vbox->addLayout(bottom_overlay);

	layout->addWidget(m_thumb_container);

	// Game Badge row
	m_game_badge = new QLabel(this);
	m_game_badge->setFixedHeight(18);
	m_game_badge->setObjectName("PlayTapeClipGame");
	layout->addWidget(m_game_badge);

	// Title Label
	m_title_label = new QLabel(this);
	m_title_label->setFixedHeight(20);
	m_title_label->setObjectName("PlayTapeClipTitle");
	m_title_label->setWordWrap(false);
	m_title_label->setTextFormat(Qt::PlainText);
	layout->addWidget(m_title_label);

	// Metadata Row (Date • Size • Audio)
	m_meta_label = new QLabel(this);
	m_meta_label->setFixedHeight(16);
	m_meta_label->setObjectName("PlayTapeClipMeta");
	layout->addWidget(m_meta_label);

	// Action buttons row
	auto *btn_row = new QHBoxLayout();
	btn_row->setContentsMargins(0, 2, 0, 0);
	btn_row->setSpacing(6);

	m_play_btn = new QPushButton(tr_text("PlayTape.Clips.Play", "Odtwórz"), this);
	m_play_btn->setObjectName("PlayTapeClipPlay");
	m_play_btn->setIcon(IconHelper::play_icon(12, QColor("#B79CFF")));
	m_play_btn->setProperty("class", "PlayTapeClipAction");
	m_play_btn->setFixedHeight(30);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipCardWidget::on_play_clicked);
	btn_row->addWidget(m_play_btn, 1);

	m_edit_btn = new QPushButton(tr_text("PlayTape.Clips.Edit", "Edytuj"), this);
	m_edit_btn->setObjectName("PlayTapeClipEdit");
	m_edit_btn->setIcon(IconHelper::scissors_icon(12, QColor("#F3F1FF")));
	m_edit_btn->setProperty("class", "PlayTapeClipAction");
	m_edit_btn->setFixedHeight(30);
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipCardWidget::on_edit_clicked);
	btn_row->addWidget(m_edit_btn, 1);

	m_menu_btn = new QPushButton(this);
	m_menu_btn->setIcon(IconHelper::more_vert_icon(14, QColor("#8F8AB0")));
	m_menu_btn->setFixedSize(32, 30);
	m_menu_btn->setProperty("class", "PlayTapeClipAction");
	m_menu_btn->setToolTip(tr_text("PlayTape.Clips.MoreOptions", "Więcej opcji..."));
	m_menu_btn->setAccessibleName(m_menu_btn->toolTip());
	connect(m_menu_btn, &QPushButton::clicked, this, &ClipCardWidget::on_more_menu_requested);
	btn_row->addWidget(m_menu_btn);

	layout->addLayout(btn_row);
}

void ClipCardWidget::refresh_display()
{
	// Game badge
	const QString game = m_meta.game_name.empty() ? tr_text("PlayTape.Clips.OtherGame", "Inne nagrania")
						       : QString::fromStdString(m_meta.game_name);
	const QString icon = game_icon_path(game); // L-08c
	if (!icon.isEmpty()) {
		m_game_badge->setTextFormat(Qt::RichText);
		m_game_badge->setText(QString("<img src=\"%1\" width=\"13\" height=\"13\">&nbsp;%2")
					      .arg(QUrl::fromLocalFile(icon).toString(), game.toHtmlEscaped()));
	} else {
		m_game_badge->setTextFormat(Qt::PlainText);
		m_game_badge->setText(game);
	}

	update_display_title();

	// Metadata
	QStringList meta_parts{QString::fromStdString(m_meta.formatted_date()),
			       QString::fromStdString(m_meta.formatted_size())};
	if (!m_meta.audio_tracks_badge().empty()) {
		meta_parts << QString::fromStdString(m_meta.audio_tracks_badge());
	}
	QString meta_text = meta_parts.join(" • ");
	m_meta_label->setText(meta_text);

	// Badges
	m_duration_badge->setText(QString::fromStdString(m_meta.formatted_duration()));
	m_duration_badge->setVisible(m_meta.duration_seconds > 0.0);
	const QString quality = QString::fromStdString(m_meta.quality_badge());
	m_codec_badge->setText(quality);
	m_codec_badge->setVisible(!quality.isEmpty());
	m_missing_badge->setVisible(m_meta.is_missing);
	m_play_btn->setEnabled(!m_meta.is_missing);
	m_edit_btn->setEnabled(!m_meta.is_missing);
	m_export_badge->setVisible(m_meta.is_exported && !m_meta.is_missing);

	if (m_meta.is_smart_clip && !m_meta.is_missing) {
		m_smart_badge->setVisible(true);
		if (!m_meta.smart_event_type.empty()) {
			m_smart_badge->setText(QString("⚡ %1").arg(QString::fromStdString(m_meta.smart_event_type)));
		} else {
			m_smart_badge->setText("⚡ SMART");
		}
		m_smart_badge->setToolTip(QString::fromStdString(m_meta.smart_event_description));
	} else {
		m_smart_badge->setVisible(false);
	}

	// Favorite button state by QSS class property (AP-04).
	m_fav_btn->setIcon(IconHelper::star_icon(m_meta.is_favorite, 14,
						m_meta.is_favorite ? QColor("#F5B544") : QColor("#8B87AD")));
	m_fav_btn->setProperty("favorite", m_meta.is_favorite);
	m_fav_btn->style()->unpolish(m_fav_btn);
	m_fav_btn->style()->polish(m_fav_btn);
	m_fav_btn->setToolTip(m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
						 : tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));

	// Thumbnail
	QString current_thumb = QString::fromStdString(m_meta.thumbnail_path);
	if (!current_thumb.isEmpty() && QFileInfo::exists(current_thumb)) {
		if (m_loaded_thumbnail_path == current_thumb && !m_still_thumbnail.isNull()) {
			return; // Thumbnail already loaded and active
		}
		QPixmap pm(current_thumb);
		if (!pm.isNull()) {
			set_still_thumbnail(pm);
			m_loaded_thumbnail_path = current_thumb;
			return;
		}
	}
	m_loaded_thumbnail_path.clear();

	// Polished thumbnail fallback placeholder
	QSize sz = m_thumb_label->size();
	if (sz.width() <= 0 || sz.height() <= 0) sz = QSize(248, 138);
	QPixmap placeholder(sz);
	placeholder.fill(Qt::transparent);
	{
		QPainter p(&placeholder);
		p.setRenderHint(QPainter::Antialiasing);
		QLinearGradient grad(0, 0, placeholder.width(), placeholder.height());
		grad.setColorAt(0, QColor("#171233"));
		grad.setColorAt(1, QColor("#211A4D"));
		p.setBrush(grad);
		p.setPen(QPen(QColor("#332B63"), 1));
		p.drawRoundedRect(placeholder.rect().adjusted(1, 1, -1, -1), 6, 6);

		QPixmap icon_pm = IconHelper::film_icon(32, QColor("#8F8AB0")).pixmap(32, 32);
		p.drawPixmap((placeholder.width() - 32) / 2, (placeholder.height() - 32) / 2, icon_pm);
	}
	set_still_thumbnail(placeholder);
}

void ClipCardWidget::update_thumbnail(const QString &thumb_path)
{
	m_meta.thumbnail_path = thumb_path.toStdString();
	if (QFileInfo::exists(thumb_path)) {
		QPixmap pm(thumb_path);
		if (!pm.isNull()) {
			set_still_thumbnail(pm);
			m_loaded_thumbnail_path = thumb_path;
		}
	}
}

void ClipCardWidget::set_still_thumbnail(const QPixmap &pixmap)
{
	m_still_thumbnail = pixmap;
	if (m_preview_frame < 0) {
		m_thumb_label->setPixmap(m_still_thumbnail);
	}
}

void ClipCardWidget::set_preview_path(const QString &path)
{
	if (m_preview_path != path) {
		clear_preview();
		m_preview_path = path;
	}
}

bool ClipCardWidget::show_preview_at(double progress)
{
	if (m_preview_sprite.isNull()) {
		if (m_preview_path.isEmpty()) {
			return false;
		}
		QPixmap sprite(m_preview_path);
		if (sprite.size() != QSize(clip_preview_frames * clip_preview_frame_width, clip_preview_frame_height)) {
			return false;
		}
		m_preview_sprite = sprite;
	}
	const int frame = std::min(clip_preview_frames - 1,
				   static_cast<int>(std::clamp(progress, 0.0, 1.0) * clip_preview_frames));
	if (frame != m_preview_frame) {
		m_preview_frame = frame;
		m_thumb_label->setPixmap(m_preview_sprite.copy(frame * clip_preview_frame_width, 0,
							       clip_preview_frame_width, clip_preview_frame_height));
	}
	return true;
}

void ClipCardWidget::clear_preview()
{
	if (m_preview_frame >= 0) {
		m_preview_frame = -1;
		m_preview_sprite = QPixmap();
		m_thumb_label->setPixmap(m_still_thumbnail);
	}
}

bool ClipCardWidget::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_thumb_container && event->type() == QEvent::Enter) {
		const auto *enter = static_cast<QEnterEvent *>(event);
		show_preview_at(enter->position().x() / m_thumb_container->width());
	} else if (event->type() == QEvent::MouseMove && !m_preview_sprite.isNull()) {
		const auto *move = static_cast<QMouseEvent *>(event);
		const auto *surface = static_cast<QWidget *>(watched);
		show_preview_at(move->position().x() / surface->width());
	} else if (watched == m_thumb_container && (event->type() == QEvent::Leave || event->type() == QEvent::Hide)) {
		clear_preview();
	}
	return QFrame::eventFilter(watched, event);
}

void ClipCardWidget::on_play_clicked()
{
	if (!m_meta.is_missing) {
		emit play_requested(QString::fromStdString(m_meta.file_path));
	}
}

void ClipCardWidget::on_edit_clicked()
{
	emit edit_requested(QString::fromStdString(m_meta.file_path));
}

void ClipCardWidget::on_favorite_clicked()
{
	bool new_fav = !m_meta.is_favorite;
	m_meta.is_favorite = new_fav;
	refresh_display();
	emit favorite_toggled(QString::fromStdString(m_meta.id), new_fav);
}

void ClipCardWidget::on_more_menu_requested()
{
	QMenu menu(this);

	auto *act_copy_file =
		menu.addAction(tr_text("PlayTape.Clips.CopyFile", "Kopiuj plik (wklej w Discordzie lub folderze)"));
	auto *act_folder = menu.addAction(tr_text("PlayTape.Clips.ShowInFolder", "Pokaż w folderze"));
	auto *act_ext_play = menu.addAction(tr_text("PlayTape.Clips.OpenExternal", "Odtwórz w odtwarzaczu systemowym"));
	menu.addSeparator();
	auto *act_rename = menu.addAction(tr_text("PlayTape.Clips.Rename", "Zmień nazwę wyświetlaną..."));
	auto *act_fav = menu.addAction(m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
							  : tr_text("PlayTape.Clips.Favorite", "Oznacz jako ulubione"));
	auto *act_copy = menu.addAction(tr_text("PlayTape.Clips.CopyPath", "Kopiuj ścieżkę pliku"));
	menu.addSeparator();
	auto *act_del = menu.addAction(tr_text("PlayTape.Clips.Delete", "Przenieś do Kosza..."));

	act_copy_file->setEnabled(!m_meta.is_missing);
	act_ext_play->setEnabled(!m_meta.is_missing);
	const QPoint position = m_menu_btn->hasFocus() && !rect().contains(mapFromGlobal(QCursor::pos()))
		? m_menu_btn->mapToGlobal(QPoint(0, m_menu_btn->height())) : QCursor::pos();
	QAction *selected = menu.exec(position);
	if (!selected) return;

	if (selected == act_rename) {
		emit rename_requested(QString::fromStdString(m_meta.id));
	} else if (selected == act_fav) {
		on_favorite_clicked();
	} else if (selected == act_ext_play) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(m_meta.file_path)));
	} else if (selected == act_folder) {
		emit show_in_folder_requested(QString::fromStdString(m_meta.file_path));
	} else if (selected == act_copy) {
		emit copy_path_requested(QString::fromStdString(m_meta.file_path));
	} else if (selected == act_copy_file) {
		emit copy_file_requested(QString::fromStdString(m_meta.file_path));
	} else if (selected == act_del) {
		emit delete_requested(QString::fromStdString(m_meta.id));
	}
}

void ClipCardWidget::keyPressEvent(QKeyEvent *event)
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

void ClipCardWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton &&
	    (m_selection_mode || (event->modifiers() & Qt::ControlModifier))) {
		setFocus(Qt::MouseFocusReason);
		emit selection_toggled(QString::fromStdString(m_meta.id), !m_selected);
		event->accept();
		return;
	}
	if (event->button() == Qt::LeftButton) {
		setFocus(Qt::MouseFocusReason);
		m_press_pos = event->position().toPoint();
		m_press_active = true;
	}
	QFrame::mousePressEvent(event);
}

void ClipCardWidget::mouseMoveEvent(QMouseEvent *event)
{
	if (m_selection_mode) {
		QFrame::mouseMoveEvent(event);
		return;
	}
	if (!m_press_active || !(event->buttons() & Qt::LeftButton)) {
		QFrame::mouseMoveEvent(event);
		return;
	}
	if ((event->position().toPoint() - m_press_pos).manhattanLength() < QApplication::startDragDistance()) {
		return;
	}
	m_press_active = false;
	const QString path = QString::fromStdString(m_meta.file_path);
	if (path.isEmpty() || !QFile::exists(path)) {
		return;
	}
	auto *mime = new QMimeData();
	mime->setUrls({QUrl::fromLocalFile(path)});
	auto *drag = new QDrag(this);
	drag->setMimeData(mime);
	if (m_thumb_label && !m_thumb_label->pixmap().isNull()) {
		drag->setPixmap(m_thumb_label->pixmap().scaledToWidth(160, Qt::SmoothTransformation));
	}
	drag->exec(Qt::CopyAction);
}

void ClipCardWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		if (m_selection_mode || (event->modifiers() & Qt::ControlModifier)) {
			event->accept();
			return;
		}
		m_press_active = false;
		emit play_requested(QString::fromStdString(m_meta.file_path));
		return;
	}
	QFrame::mouseDoubleClickEvent(event);
}

} // namespace playtape::frontend
