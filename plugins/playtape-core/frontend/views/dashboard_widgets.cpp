#include "frontend/views/dashboard_widgets.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QEnterEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

constexpr int kHeroPad = 24;

constexpr const char *kDisplay = "Red Hat Display";

QFont text_font(const QWidget *widget, int px, QFont::Weight weight, const char *family = nullptr)
{
	QFont font = widget->font();
	if (family) font.setFamilies({QString::fromLatin1(family), font.family()});
	font.setPixelSize(px);
	font.setWeight(weight);
	return font;
}

QFont mono_font(const QWidget *widget, int px, QFont::Weight weight)
{
	QFont font = text_font(widget, px, weight);
	font.setFamilies(mono_families());
	return font;
}

struct TextStyle {
	QFont font;
	const char *color; // theme token
};

void draw_line(QPainter &painter, const QRectF &rect, const QString &text, const TextStyle &style)
{
	painter.setFont(style.font);
	painter.setPen(theme_color(style.color));
	const QString fitted = QFontMetrics(style.font).elidedText(text, Qt::ElideRight, static_cast<int>(rect.width()));
	painter.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter, fitted);
}

// The image fills the rounded rectangle and keeps its proportions; without one a film frame is drawn.
void draw_cover(QPainter &painter, const QRectF &rect, qreal radius, const QPixmap &image)
{
	painter.save();
	QPainterPath clip;
	clip.addRoundedRect(rect, radius, radius);
	painter.setClipPath(clip);
	painter.fillRect(rect, theme_color("@surface2@"));
	if (image.isNull()) {
		const int side = qMin(28, static_cast<int>(rect.height() / 2));
		const QRect icon(rect.center().toPoint() - QPoint(side / 2, side / 2), QSize(side, side));
		IconHelper::film_icon(side, theme_color("@textMuted@")).paint(&painter, icon);
	} else {
		QRectF target(QPointF(), QSizeF(image.size()).scaled(rect.size(), Qt::KeepAspectRatioByExpanding));
		target.moveCenter(rect.center());
		painter.drawPixmap(target, image, QRectF(image.rect()));
	}
	painter.restore();
}

struct Chip {
	QString text;
	QFont font;
	QColor back;
};

// Small dark label standing on `corner`, its bottom left; `right` makes it the bottom right.
void draw_chip(QPainter &painter, const QPointF &corner, bool right, const Chip &chip)
{
	const QSizeF size(QFontMetrics(chip.font).horizontalAdvance(chip.text) + 14, 18);
	const QRectF area(QPointF(right ? corner.x() - size.width() : corner.x(), corner.y() - size.height()), size);
	painter.setPen(Qt::NoPen);
	painter.setBrush(chip.back);
	painter.drawRoundedRect(area, 4, 4);
	painter.setFont(chip.font);
	painter.setPen(theme_color("@text@"));
	painter.drawText(area, Qt::AlignCenter, chip.text);
}

} // namespace

ClipTile::ClipTile(Look look, QWidget *parent) : QAbstractButton(parent), m_look(look)
{
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::TabFocus); // the focus ring is a keyboard affordance only
	set_look(look);
}

void ClipTile::set_look(Look look)
{
	m_look = look;
	setEnabled(look != Look::Pending);
	if (look == Look::Row) setFixedHeight(63);
	if (look == Look::Game) setFixedHeight(44);
	update();
}

void ClipTile::set_data(const TileData &data)
{
	m_data = data;
	const QString spoken = QStringList{data.title, data.meta, data.badge}.join(QStringLiteral(" ")).trimmed();
	setAccessibleName(spoken);
	setToolTip(data.title);
	update();
}

void ClipTile::enterEvent(QEnterEvent *event)
{
	QAbstractButton::enterEvent(event);
	update();
}

void ClipTile::leaveEvent(QEvent *event)
{
	QAbstractButton::leaveEvent(event);
	update();
}

QRectF ClipTile::cover_rect() const
{
	if (m_look == Look::Row) return QRectF(0, 0, 112, 63);
	if (m_look == Look::Game) return QRectF(0, 4, 36, 36);
	return QRectF(0, 0, width(), width() * 9.0 / 16.0);
}

void ClipTile::paint_badges(QPainter &painter, const QRectF &cover) const
{
	const QColor shade(5, 5, 7, 205);
	const bool small = m_look == Look::Row;
	const qreal inset = small ? 4 : 8;
	if (!m_data.badge.isEmpty()) {
		draw_chip(painter, cover.bottomRight() - QPointF(inset, inset), true,
			  {m_data.badge, mono_font(this, small ? 11 : 12, QFont::DemiBold), shade});
	}
	if (m_look != Look::Card) return;
	if (!m_data.tag.isEmpty()) {
		draw_chip(painter, cover.bottomLeft() + QPointF(inset, -inset), false,
			  {m_data.tag, text_font(this, 11, QFont::Bold), theme_color("@accentStrong@")});
	}
	if (m_data.favorite) {
		const QRect star(static_cast<int>(cover.right()) - 30, static_cast<int>(cover.top()) + 8, 22, 22);
		painter.setPen(Qt::NoPen);
		painter.setBrush(shade);
		painter.drawRoundedRect(star, 6, 6);
		IconHelper::star_icon(true, 14, theme_color("@warning@")).paint(&painter, star.adjusted(4, 4, -4, -4));
	}
}

void ClipTile::paint_cover(QPainter &painter, const QRectF &cover) const
{
	const qreal radius = m_look == Look::Card ? 8 : 6;
	draw_cover(painter, cover, radius, m_data.image);
	if (underMouse() || hasFocus()) {
		painter.setPen(QPen(theme_color(hasFocus() ? "@accent@" : "@strokeHover@"), 2));
		painter.setBrush(Qt::NoBrush);
		painter.drawRoundedRect(cover.adjusted(1, 1, -1, -1), radius, radius);
	}
	paint_badges(painter, cover);
}

void ClipTile::paint_texts(QPainter &painter, const QRectF &area) const
{
	const bool card = m_look == Look::Card;
	const qreal middle = area.center().y();
	const QRectF title = card ? QRectF(area.left(), area.top() + 8, area.width(), 18)
				  : QRectF(area.left(), middle - 19, area.width(), 18);
	const QFont font = text_font(this, 13, QFont::DemiBold);
	const TextStyle meta{text_font(this, 12, QFont::Normal), "@textMuted@"};
	// A long title in the session list takes a second line, as in the mockup.
	if (m_look == Look::Row && QFontMetrics(font).horizontalAdvance(m_data.title) > area.width()) {
		const QRectF lines(area.left(), middle - 27, area.width(), 36);
		painter.setFont(font);
		painter.setPen(theme_color("@text@"));
		painter.drawText(lines, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignVCenter, m_data.title);
		draw_line(painter, QRectF(area.left(), lines.bottom() + 2, area.width(), 16), m_data.meta, meta);
		return;
	}
	draw_line(painter, title, m_data.title, {font, "@text@"});
	draw_line(painter, QRectF(area.left(), title.bottom() + 2, area.width(), 16), m_data.meta, meta);
}

// The session list while a save runs: a dashed place for the thumbnail and what is coming.
void ClipTile::paint_pending_row(QPainter &painter, const QRectF &cover) const
{
	painter.setPen(QPen(theme_color("@accentStrong@"), 1, Qt::DashLine));
	painter.setBrush(Qt::NoBrush);
	painter.drawRoundedRect(cover.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
	// A still ring: nothing is animated while the file is written.
	painter.setPen(QPen(theme_color("@accent@"), 2, Qt::SolidLine, Qt::RoundCap));
	painter.drawArc(QRectF(cover.center() - QPointF(8, 8), QSizeF(16, 16)), 90 * 16, -270 * 16);
	const qreal left = cover.right() + 14;
	draw_line(painter, QRectF(left, cover.center().y() - 19, width() - left, 18), m_data.title,
		  {text_font(this, 13, QFont::DemiBold), "@accent@"});
	draw_line(painter, QRectF(left, cover.center().y() + 1, width() - left, 16), m_data.meta,
		  {mono_font(this, 11, QFont::Normal), "@textMuted@"});
}

void ClipTile::paint_pending(QPainter &painter, const QRectF &cover) const
{
	painter.setPen(QPen(theme_color("@strokeHover@"), 1, Qt::DashLine));
	painter.setBrush(theme_color("@surface@"));
	painter.drawRoundedRect(cover.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
	painter.setFont(text_font(this, 13, QFont::DemiBold));
	painter.setPen(theme_color("@textSecondary@"));
	painter.drawText(cover, Qt::AlignCenter, m_data.title);
}

void ClipTile::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
	const QRectF cover = cover_rect();
	if (m_data.pending) {
		paint_pending_row(painter, cover);
		return;
	}
	if (m_look == Look::Pending) {
		paint_pending(painter, cover);
		return;
	}
	paint_cover(painter, cover);
	if (m_look == Look::Card) {
		paint_texts(painter, QRectF(0, cover.bottom(), width(), height() - cover.bottom()));
		return;
	}
	const qreal left = cover.right() + (m_look == Look::Row ? 14 : 12);
	const qreal right = m_look == Look::Game ? 24 : 0;
	paint_texts(painter, QRectF(left, cover.top(), width() - left - right, cover.height()));
	if (m_look == Look::Game) {
		IconHelper::chevron_right_icon(16, theme_color("@textMuted@"))
			.paint(&painter, QRect(width() - 20, height() / 2 - 8, 16, 16));
	}
}

HeroCard::HeroCard(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeHero");
	setMinimumHeight(240);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	setCursor(Qt::PointingHandCursor);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(kHeroPad, kHeroPad, kHeroPad, 18);
	layout->addStretch(1);
	auto *actions = new QHBoxLayout();
	actions->setSpacing(10);
	const QColor ink = theme_color("@text@");
	const struct {
		QPushButton **button;
		const char *name;
		const char *cls;
		QString text;
		QIcon icon;
		void (HeroCard::*signal)(const QString &);
	} specs[] = {
		{&m_play, "PlayTapeHeroPlay", "PlayTapePrimaryBtn", tr_text("PlayTape.Recent.Play", "Odtwórz"),
		 IconHelper::play_icon(16, ink), &HeroCard::play_requested},
		{&m_trim, "PlayTapeHeroTrim", "PlayTapeSecondaryBtn", tr_text("PlayTape.Home.Trim", "Przytnij"),
		 IconHelper::scissors_icon(16, ink), &HeroCard::trim_requested},
		{&m_share, "PlayTapeHeroShare", "PlayTapeSecondaryBtn", tr_text("PlayTape.Home.Share", "Udostępnij"),
		 IconHelper::send_icon(16, ink), &HeroCard::share_requested},
	};
	for (const auto &spec : specs) {
		auto *button = new QPushButton(spec.text, this);
		button->setObjectName(spec.name);
		button->setProperty("class", spec.cls);
		button->setIcon(spec.icon);
		button->setIconSize(QSize(16, 16));
		const auto signal = spec.signal;
		connect(button, &QPushButton::clicked, this, [this, signal]() {
			if (!m_path.isEmpty()) emit (this->*signal)(m_path);
		});
		actions->addWidget(button);
		*spec.button = button;
	}
	m_share->setToolTip(tr_text("PlayTape.Home.ShareTip", "Kopiuje plik klipu do schowka"));
	actions->addStretch(1);
	layout->addLayout(actions);
}

void HeroCard::set_clip(const QString &path, const QString &title, const QString &meta, const QPixmap &image)
{
	m_path = path;
	m_title = title;
	m_meta = meta;
	m_image = image;
	for (QPushButton *button : {m_play, m_trim, m_share}) button->setVisible(!path.isEmpty());
	setAccessibleName(title);
	setAccessibleDescription(meta);
	update();
}

void HeroCard::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
	draw_cover(painter, rect(), 12, m_image);

	// Scrim under the title so it stays readable on any frame.
	QLinearGradient scrim(0, height() * 0.4, 0, height());
	scrim.setColorAt(0.0, QColor(5, 5, 7, 0));
	scrim.setColorAt(1.0, QColor(5, 5, 7, 235));
	QPainterPath shape;
	shape.addRoundedRect(rect(), 12, 12);
	painter.fillPath(shape, scrim);

	const int bottom = m_play->isHidden() ? height() - 20 : m_play->y();
	const qreal wide = width() - 2 * kHeroPad;
	draw_line(painter, QRectF(kHeroPad, bottom - 40, wide, 20), m_meta,
		  {mono_font(this, 12, QFont::Normal), "@textSecondary@"});
	draw_line(painter, QRectF(kHeroPad, bottom - 82, wide, 40), m_title,
		  {text_font(this, 30, QFont::Bold, kDisplay), "@text@"});
}

void HeroCard::mouseReleaseEvent(QMouseEvent *event)
{
	QFrame::mouseReleaseEvent(event);
	if (event->button() != Qt::LeftButton || m_path.isEmpty()) return;
	if (rect().contains(event->position().toPoint())) emit play_requested(m_path);
}

} // namespace playtape::frontend
