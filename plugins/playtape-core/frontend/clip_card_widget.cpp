#include "clip_card_widget.hpp"

#include "clip_cover.hpp"
#include "clip_preview_cache.hpp"
#include "game_icon_cache.hpp"
#include "icon_helper.hpp"
#include "tr_text.hpp"
#include "views/clip_text.hpp"
#include "workspace_theme.hpp"

#include <QCheckBox>
#include <QDate>
#include <QEnterEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace playtape::frontend {

namespace {

// "21:04" under the "Today" heading, otherwise the same words as on the Start page.
QString card_day(int64_t created_at)
{
	const QDateTime when = QDateTime::fromSecsSinceEpoch(created_at);
	if (created_at > 0 && when.date() == QDate::currentDate()) return when.toString(QStringLiteral("HH:mm"));
	return clip_day(created_at);
}

QString smart_tag(const core::ClipMetadata &clip)
{
	if (clip.is_smart_clip) {
		return QStringLiteral("⚡ %1").arg(clip.smart_event_type.empty()
							  ? QStringLiteral("SMART") // PT_NO_LOC
							  : QString::fromStdString(clip.smart_event_type));
	}
	return clip.is_exported ? tr_text("PlayTape.Clips.ExportBadge", "EKSPORT") : QString();
}

QPixmap placeholder(const QSize &size)
{
	QPixmap picture(size);
	picture.fill(theme_color("@surface2@"));
	QPainter painter(&picture);
	IconHelper::film_icon(32, theme_color("@textMuted@"))
		.paint(&painter, QRect(size.width() / 2 - 16, size.height() / 2 - 16, 32, 32));
	return picture;
}

} // namespace

ClipCardWidget::ClipCardWidget(const core::ClipMetadata &metadata, QWidget *parent) : ClipItemWidget(metadata, parent)
{
	setObjectName("PlayTapeClipCard");
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	setup_ui();
	set_card_width(247);
	refresh_display();
}

void ClipCardWidget::setup_ui()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	m_thumb_container = new QFrame(this);
	m_thumb_container->setObjectName("PlayTapeClipPoster");
	m_thumb_container->setMouseTracking(true);
	m_thumb_container->installEventFilter(this);
	auto *thumb_layout = new QVBoxLayout(m_thumb_container);
	thumb_layout->setContentsMargins(0, 0, 0, 0);
	m_thumb_label = new ClipCover(m_thumb_container);
	m_thumb_label->setObjectName("PlayTapeClipArt");
	m_thumb_label->setMouseTracking(true);
	m_thumb_label->installEventFilter(this);
	thumb_layout->addWidget(m_thumb_label);
	build_overlays();
	layout->addWidget(m_thumb_container);
	layout->addSpacing(8);

	m_title_label = new QLabel(this);
	m_title_label->setObjectName("PlayTapeClipTitle");
	m_title_label->setTextFormat(Qt::PlainText);
	m_title_label->setFixedHeight(20);
	layout->addWidget(m_title_label);
	m_meta_label = new QLabel(this);
	m_meta_label->setObjectName("PlayTapeClipMeta");
	m_meta_label->setFixedHeight(18);
	layout->addWidget(m_meta_label);
}

// Check box and star on top, tag and length at the bottom; the missing sign in the middle.
void ClipCardWidget::build_overlays()
{
	auto *overlay = new QVBoxLayout(m_thumb_label);
	overlay->setContentsMargins(8, 8, 8, 8);

	auto *top = new QHBoxLayout();
	top->addWidget(make_select_check(m_thumb_label), 0, Qt::AlignTop);
	top->addStretch(1);
	m_fav_btn = new QPushButton(m_thumb_label);
	m_fav_btn->setObjectName("PlayTapeClipFav");
	m_fav_btn->setFixedSize(26, 26);
	m_fav_btn->setCursor(Qt::PointingHandCursor);
	m_fav_btn->setFocusPolicy(Qt::NoFocus); // the keyboard path is the context menu
	connect(m_fav_btn, &QPushButton::clicked, this, [this] { toggle_favorite(); });
	top->addWidget(m_fav_btn, 0, Qt::AlignTop);
	overlay->addLayout(top);

	overlay->addStretch(1);
	m_missing_badge = new QLabel(m_thumb_label);
	m_missing_badge->setObjectName("PlayTapeClipMissing");
	m_missing_badge->setPixmap(IconHelper::file_x_icon(20, theme_color("@warning@")).pixmap(20, 20));
	m_missing_badge->setFixedSize(40, 40);
	m_missing_badge->setAlignment(Qt::AlignCenter);
	overlay->addWidget(m_missing_badge, 0, Qt::AlignHCenter);
	overlay->addStretch(1);

	auto *bottom = new QHBoxLayout();
	m_tag_badge = new QLabel(m_thumb_label);
	m_tag_badge->setProperty("class", "PlayTapeClipBadgeSmart");
	bottom->addWidget(m_tag_badge, 0, Qt::AlignBottom);
	bottom->addStretch(1);
	m_duration_badge = new QLabel(m_thumb_label);
	m_duration_badge->setProperty("class", "PlayTapeClipBadgeDuration");
	bottom->addWidget(m_duration_badge, 0, Qt::AlignBottom);
	overlay->addLayout(bottom);
}

void ClipCardWidget::set_card_width(int width)
{
	if (m_card_width == width) return;
	m_card_width = width;
	setFixedSize(sizeHint());
	m_thumb_container->setFixedSize(width, width * 9 / 16);
	update_texts();
}

void ClipCardWidget::update_texts()
{
	const QFontMetrics title_metrics(m_title_label->font());
	m_title_label->setText(title_metrics.elidedText(title(), Qt::ElideRight, m_card_width));
	m_title_label->setToolTip(title());

	m_meta_label->setProperty("missing", m_meta.is_missing);
	m_meta_label->style()->unpolish(m_meta_label);
	m_meta_label->style()->polish(m_meta_label);
	if (m_meta.is_missing) {
		m_meta_label->setTextFormat(Qt::PlainText);
		m_meta_label->setText(tr_text("PlayTape.Clips.BadgeMissing", "Plik niedostępny"));
		return;
	}
	const QString game = clip_game(m_meta);
	const QString facts = dotted({game, card_day(m_meta.created_at), clip_size(m_meta)});
	const QString icon = game_icon_path(game); // L-08c
	if (icon.isEmpty()) {
		m_meta_label->setTextFormat(Qt::PlainText);
		m_meta_label->setText(facts);
		return;
	}
	m_meta_label->setTextFormat(Qt::RichText);
	m_meta_label->setText(QStringLiteral("<img src=\"%1\" width=\"13\" height=\"13\">&nbsp;%2")
				      .arg(QUrl::fromLocalFile(icon).toString(), facts.toHtmlEscaped()));
}

void ClipCardWidget::update_ring()
{
	const char *ring = hasFocus() ? "focus" : underMouse() ? "hover" : ""; // PT_NO_LOC
	m_thumb_container->setProperty("ring", QString::fromLatin1(ring));
	m_thumb_container->style()->unpolish(m_thumb_container);
	m_thumb_container->style()->polish(m_thumb_container);
	update_favorite();
}

// The star shows on favorites, and on the card under the pointer or keyboard focus.
void ClipCardWidget::update_favorite()
{
	m_fav_btn->setIcon(IconHelper::star_icon(m_meta.is_favorite, 14,
						 theme_color(m_meta.is_favorite ? "@warning@" : "@text@")));
	m_fav_btn->setToolTip(m_meta.is_favorite ? tr_text("PlayTape.Clips.Unfavorite", "Usuń z ulubionych")
						 : tr_text("PlayTape.Clips.Favorite", "Dodaj do ulubionych"));
	m_fav_btn->setAccessibleName(m_fav_btn->toolTip());
	m_fav_btn->setVisible(m_meta.is_favorite || underMouse() || hasFocus());
}

void ClipCardWidget::refresh_display()
{
	update_texts();
	update_favorite();

	m_duration_badge->setText(clip_length(m_meta));
	m_duration_badge->setVisible(!m_duration_badge->text().isEmpty());
	m_tag_badge->setText(smart_tag(m_meta));
	m_tag_badge->setToolTip(QString::fromStdString(m_meta.smart_event_description));
	m_tag_badge->setVisible(!m_meta.is_missing && !m_tag_badge->text().isEmpty());
	m_missing_badge->setVisible(m_meta.is_missing);
	// Resolution and codec are not on the card face in the design; the picture still tells them.
	m_thumb_label->setToolTip(QString::fromStdString(m_meta.quality_badge()));

	const QString thumb = QString::fromStdString(m_meta.thumbnail_path);
	if (!thumb.isEmpty() && thumb == m_loaded_thumbnail_path) return;
	QPixmap picture(thumb);
	m_loaded_thumbnail_path = picture.isNull() ? QString() : thumb;
	set_still_thumbnail(picture.isNull() ? placeholder(QSize(320, 180)) : picture);
}

void ClipCardWidget::update_thumbnail(const QString &thumb_path)
{
	m_meta.thumbnail_path = thumb_path.toStdString();
	const QPixmap picture(thumb_path);
	if (picture.isNull()) return;
	m_loaded_thumbnail_path = thumb_path;
	set_still_thumbnail(picture);
}

void ClipCardWidget::set_still_thumbnail(const QPixmap &pixmap)
{
	m_still_thumbnail = pixmap;
	if (m_meta.is_missing) {
		QPainter painter(&m_still_thumbnail);
		painter.fillRect(m_still_thumbnail.rect(), QColor(5, 5, 7, 175));
	}
	if (m_preview_frame < 0) m_thumb_label->setPixmap(m_still_thumbnail);
}

QPixmap ClipCardWidget::drag_pixmap() const
{
	return m_thumb_label->pixmap();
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
		if (m_preview_path.isEmpty()) return false;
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
	if (m_preview_frame < 0) return;
	m_preview_frame = -1;
	m_preview_sprite = QPixmap();
	m_thumb_label->setPixmap(m_still_thumbnail);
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
	return ClipItemWidget::eventFilter(watched, event);
}

void ClipCardWidget::enterEvent(QEnterEvent *event)
{
	ClipItemWidget::enterEvent(event);
	update_ring();
}

void ClipCardWidget::leaveEvent(QEvent *event)
{
	ClipItemWidget::leaveEvent(event);
	update_ring();
}

void ClipCardWidget::focusInEvent(QFocusEvent *event)
{
	ClipItemWidget::focusInEvent(event);
	update_ring();
}

void ClipCardWidget::focusOutEvent(QFocusEvent *event)
{
	ClipItemWidget::focusOutEvent(event);
	update_ring();
}

} // namespace playtape::frontend
