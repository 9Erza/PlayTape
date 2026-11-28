#include "clip_card_widget.hpp"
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
#include <QDesktopServices>
#include <QUrl>
#include <QApplication>
#include <QDrag>
#include <QFile>
#include <QMimeData>
#include <QMouseEvent>

#include <algorithm>

namespace playtape::frontend {

ClipCardWidget::ClipCardWidget(const core::ClipMetadata &metadata, QWidget *parent)
	: QFrame(parent)
	, m_meta(metadata)
{
	setObjectName("PlayTapeClipCard");
	setFixedSize(270, 275);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	setStyleSheet(
		"QFrame#PlayTapeClipCard {"
		"  background-color: #161B26;"
		"  border: 1px solid #303847;"
		"  border-radius: 12px;"
		"}"
		"QFrame#PlayTapeClipCard:hover {"
		"  border: 1px solid #8B7BFF;"
		"  background-color: #1D2431;"
		"}"
	);

	setup_ui();
	refresh_display();
	// L-10: right-click anywhere on the card opens the same menu as the ⋮ button.
	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &) { on_more_menu_requested(); });
	setToolTip(tr_text("PlayTape.Clips.CardHint", "Dwuklik: odtwórz • Przeciągnij: wyślij plik do Discorda lub folderu"));
}

void ClipCardWidget::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(10, 10, 10, 10);
	layout->setSpacing(6);

	// Thumbnail Container Frame
	m_thumb_container = new QFrame(this);
	m_thumb_container->setFixedSize(250, 140);
	m_thumb_container->setMouseTracking(true);
	m_thumb_container->installEventFilter(this);
	m_thumb_container->setStyleSheet(
		"background-color: #0b0d11;"
		"border: 1px solid #242936;"
		"border-radius: 8px;"
	);

	auto *thumb_layout = new QVBoxLayout(m_thumb_container);
	thumb_layout->setContentsMargins(0, 0, 0, 0);

	m_thumb_label = new QLabel(m_thumb_container);
	m_thumb_label->setObjectName("PlayTapeClipArt");
	m_thumb_label->setMouseTracking(true);
	m_thumb_label->installEventFilter(this);
	m_thumb_label->setFixedSize(248, 138);
	m_thumb_label->setScaledContents(true);
	m_thumb_label->setAlignment(Qt::AlignCenter);
	m_thumb_label->setStyleSheet("border-radius: 7px; background: transparent;");
	thumb_layout->addWidget(m_thumb_label);

	// Top overlay container inside thumbnail
	auto *top_overlay = new QHBoxLayout();
	top_overlay->setContentsMargins(6, 6, 6, 0);

	m_export_badge = new QLabel(tr_text("PlayTape.Clips.ExportBadge", "EKSPORT"), m_thumb_container);
	m_export_badge->setStyleSheet(
		"background-color: rgba(0, 229, 255, 0.85);"
		"color: #081318;"
		"font-size: 10px;"
		"font-weight: 800;"
		"padding: 2px 6px;"
		"border-radius: 4px;"
	);
	m_export_badge->setVisible(false);
	top_overlay->addWidget(m_export_badge);

	m_smart_badge = new QLabel("⚡ SMART", m_thumb_container);
	m_smart_badge->setStyleSheet(
		"background-color: rgba(168, 85, 247, 0.9);"
		"color: #ffffff;"
		"font-size: 10px;"
		"font-weight: 800;"
		"padding: 2px 6px;"
		"border-radius: 4px;"
	);
	m_smart_badge->setVisible(false);
	top_overlay->addWidget(m_smart_badge);

	top_overlay->addStretch(1);

	m_fav_btn = new QPushButton(m_thumb_container);
	m_fav_btn->setIcon(IconHelper::star_icon(false, 14, QColor("#8390A5")));
	m_fav_btn->setFixedSize(26, 26);
	m_fav_btn->setCursor(Qt::PointingHandCursor);
	m_fav_btn->setToolTip(tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));
	m_fav_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: rgba(13, 16, 23, 0.75);"
		"  border: 1px solid rgba(255, 255, 255, 0.1);"
		"  border-radius: 13px;"
		"}"
		"QPushButton:hover {"
		"  background-color: rgba(13, 16, 23, 0.95);"
		"  border: 1px solid #facc15;"
		"}"
	);
	connect(m_fav_btn, &QPushButton::clicked, this, &ClipCardWidget::on_favorite_clicked);
	top_overlay->addWidget(m_fav_btn);

	// Bottom overlay container inside thumbnail
	auto *bottom_overlay = new QHBoxLayout();
	bottom_overlay->setContentsMargins(6, 0, 6, 6);

	m_codec_badge = new QLabel(m_thumb_container);
	m_codec_badge->setStyleSheet(
		"background-color: rgba(15, 17, 21, 0.8);"
		"color: #cbd5e1;"
		"font-size: 10px;"
		"font-weight: 700;"
		"padding: 2px 6px;"
		"border-radius: 4px;"
	);
	bottom_overlay->addWidget(m_codec_badge);

	bottom_overlay->addStretch(1);

	m_duration_badge = new QLabel(m_thumb_container);
	m_duration_badge->setStyleSheet(
		"background-color: rgba(0, 0, 0, 0.85);"
		"color: #ffffff;"
		"font-size: 11px;"
		"font-weight: 700;"
		"padding: 2px 6px;"
		"border-radius: 4px;"
	);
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
	m_game_badge->setStyleSheet(
		"color: #8B7BFF;"
		"font-size: 11px;"
		"font-weight: 700;"
		"text-transform: uppercase;"
		"letter-spacing: 0.5px;"
	);
	layout->addWidget(m_game_badge);

	// Title Label
	m_title_label = new QLabel(this);
	m_title_label->setFixedHeight(20);
	m_title_label->setStyleSheet(
		"font-size: 13px;"
		"font-weight: 700;"
		"color: #F5F6FC;"
	);
	m_title_label->setWordWrap(false);
	layout->addWidget(m_title_label);

	// Metadata Row (Date • Size • Audio)
	m_meta_label = new QLabel(this);
	m_meta_label->setFixedHeight(16);
	m_meta_label->setStyleSheet(
		"color: #8995A9;"
		"font-size: 11px;"
	);
	layout->addWidget(m_meta_label);

	// Action buttons row
	auto *btn_row = new QHBoxLayout();
	btn_row->setContentsMargins(0, 2, 0, 0);
	btn_row->setSpacing(6);

	m_play_btn = new QPushButton(tr_text("PlayTape.Clips.Play", "Odtwórz"), this);
	m_play_btn->setIcon(IconHelper::play_icon(12, QColor("#FFFFFF")));
	m_play_btn->setProperty("class", "PlayTapePrimaryBtn");
	m_play_btn->setFixedHeight(30);
	m_play_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #8B7BFF;"
		"  color: #FFFFFF;"
		"  font-weight: 700;"
		"  font-size: 11px;"
		"  padding: 6px 12px;"
		"  border-radius: 6px;"
		"  border: none;"
		"}"
		"QPushButton:hover {"
		"  background-color: #A095FF;"
		"}"
	);
	connect(m_play_btn, &QPushButton::clicked, this, &ClipCardWidget::on_play_clicked);
	btn_row->addWidget(m_play_btn, 1);

	m_edit_btn = new QPushButton(tr_text("PlayTape.Clips.Edit", "Edytuj"), this);
	m_edit_btn->setIcon(IconHelper::scissors_icon(12, QColor("#E2E8F0")));
	m_edit_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_edit_btn->setFixedHeight(30);
	m_edit_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  color: #E2E8F0;"
		"  font-weight: 600;"
		"  font-size: 11px;"
		"  padding: 6px 10px;"
		"  border-radius: 6px;"
		"  border: 1px solid #303847;"
		"}"
		"QPushButton:hover {"
		"  background-color: #283244;"
		"  border-color: #8B7BFF;"
		"  color: #FFFFFF;"
		"}"
	);
	connect(m_edit_btn, &QPushButton::clicked, this, &ClipCardWidget::on_edit_clicked);
	btn_row->addWidget(m_edit_btn, 1);

	m_menu_btn = new QPushButton(this);
	m_menu_btn->setIcon(IconHelper::more_vert_icon(14, QColor("#8995A9")));
	m_menu_btn->setFixedSize(30, 30);
	m_menu_btn->setToolTip(tr_text("PlayTape.Clips.MoreOptions", "Więcej opcji..."));
	m_menu_btn->setStyleSheet(
		"QPushButton {"
		"  background-color: #1D2431;"
		"  border-radius: 6px;"
		"  border: 1px solid #303847;"
		"  padding: 4px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #283244;"
		"  border-color: #8B7BFF;"
		"}"
	);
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

	// Title
	QString disp = QString::fromStdString(m_meta.display_title.empty() ? m_meta.file_name : m_meta.display_title);
	QFontMetrics fm(m_title_label->font());
	m_title_label->setText(fm.elidedText(disp, Qt::ElideRight, 245));
	m_title_label->setToolTip(disp);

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
	m_export_badge->setVisible(m_meta.is_exported);

	if (m_meta.is_smart_clip) {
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

	// Favorite button styling
	if (m_meta.is_favorite) {
		m_fav_btn->setIcon(IconHelper::star_icon(true, 14, QColor("#FACC15")));
		m_fav_btn->setStyleSheet(
			"QPushButton {"
			"  background-color: rgba(234, 179, 8, 0.25);"
			"  border: 1px solid #FACC15;"
			"  border-radius: 13px;"
			"}"
		);
		m_fav_btn->setToolTip(tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych"));
	} else {
		m_fav_btn->setIcon(IconHelper::star_icon(false, 14, QColor("#8390A5")));
		m_fav_btn->setStyleSheet(
			"QPushButton {"
			"  background-color: rgba(13, 16, 23, 0.75);"
			"  border: 1px solid rgba(255, 255, 255, 0.1);"
			"  border-radius: 13px;"
			"}"
			"QPushButton:hover {"
			"  background-color: rgba(13, 16, 23, 0.95);"
			"  border: 1px solid #FACC15;"
			"}"
		);
		m_fav_btn->setToolTip(tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));
	}

	// Thumbnail
	QString current_thumb = QString::fromStdString(m_meta.thumbnail_path);
	if (!current_thumb.isEmpty() && QFileInfo::exists(current_thumb)) {
		if (m_loaded_thumbnail_path == current_thumb && !m_still_thumbnail.isNull()) {
			return; // Thumbnail already loaded and active
		}
		QPixmap pm(current_thumb);
		if (!pm.isNull()) {
			set_still_thumbnail(pm.scaled(m_thumb_label->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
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
		grad.setColorAt(0, QColor("#121620"));
		grad.setColorAt(1, QColor("#1a202c"));
		p.setBrush(grad);
		p.setPen(QPen(QColor("#242b38"), 1));
		p.drawRoundedRect(placeholder.rect().adjusted(1, 1, -1, -1), 6, 6);

		QPixmap icon_pm = IconHelper::film_icon(36, QColor("#475569")).pixmap(36, 36);
		p.drawPixmap((placeholder.width() - 36) / 2, (placeholder.height() - 36) / 2 - 10, icon_pm);

		p.setPen(QColor("#64748b"));
		p.setFont(QFont("Segoe UI Variable Text", 9, QFont::DemiBold));
		p.drawText(QRect(0, placeholder.height() / 2 + 14, placeholder.width(), 20), Qt::AlignCenter, "Klip wideo");
	}
	set_still_thumbnail(placeholder);
}

void ClipCardWidget::update_thumbnail(const QString &thumb_path)
{
	m_meta.thumbnail_path = thumb_path.toStdString();
	if (QFileInfo::exists(thumb_path)) {
		QPixmap pm(thumb_path);
		if (!pm.isNull()) {
			set_still_thumbnail(pm.scaled(m_thumb_label->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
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
	emit play_requested(QString::fromStdString(m_meta.file_path));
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
	menu.setStyleSheet(
		"QMenu {"
		"  background-color: #1a1e28;"
		"  border: 1px solid #282f3e;"
		"  border-radius: 6px;"
		"  padding: 4px;"
		"}"
		"QMenu::item {"
		"  color: #cbd5e1;"
		"  padding: 6px 20px;"
		"  border-radius: 4px;"
		"  font-size: 12px;"
		"}"
		"QMenu::item:selected {"
		"  background-color: #8B7BFF;"
		"  color: #FFFFFF;"
		"}"
		"QMenu::separator { height: 1px; background: #282f3e; margin: 4px 8px; }"
	);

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

	QAction *selected = menu.exec(QCursor::pos());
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

void ClipCardWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		m_press_pos = event->position().toPoint();
		m_press_active = true;
	}
	QFrame::mousePressEvent(event);
}

void ClipCardWidget::mouseMoveEvent(QMouseEvent *event)
{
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
		m_press_active = false;
		emit play_requested(QString::fromStdString(m_meta.file_path));
		return;
	}
	QFrame::mouseDoubleClickEvent(event);
}

} // namespace playtape::frontend
