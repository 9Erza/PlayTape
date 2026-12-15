#include "frontend/buffer_tape.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

namespace playtape::frontend {

namespace {

constexpr qreal kStripHeight = 35.0;
constexpr qreal kRadius = 6.0;

QColor with_alpha(QColor color, int alpha)
{
	color.setAlpha(alpha);
	return color;
}

// Film perforations along both edges.
void paint_holes(QPainter &painter, const QRectF &strip, const QColor &color)
{
	painter.setPen(Qt::NoPen);
	painter.setBrush(color);
	for (qreal x = strip.left() + 8; x + 7 <= strip.right() - 4; x += 17) {
		painter.drawRoundedRect(QRectF(x, strip.top() + 4, 7, 4), 1, 1);
		painter.drawRoundedRect(QRectF(x, strip.bottom() - 8, 7, 4), 1, 1);
	}
}

QColor strip_tone(logic::DeckKind kind)
{
	if (kind == logic::DeckKind::SaveFailed) return theme_color("@danger@");
	if (kind == logic::DeckKind::LowDisk) return theme_color("@warning@");
	return theme_color("@accentStrongHover@");
}

bool has_message(logic::DeckKind kind)
{
	return kind == logic::DeckKind::SaveFailed || kind == logic::DeckKind::LowDisk;
}

} // namespace

BufferTape::BufferTape(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeBufferTape");
	setFixedHeight(54);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BufferTape::set_view(const CaptureView &view)
{
	m_view = view;
	const QString length = tr_text("PlayTape.Deck.Window", "Okno bufora: ostatnie %1 s").arg(view.buffer_seconds);
	setAccessibleName(length);
	setToolTip(length);
	update();
}

QString BufferTape::message() const
{
	switch (m_view.kind) {
	case logic::DeckKind::Waiting:
		return tr_text("PlayTape.Deck.TapeWaiting", "Uruchom grę — taśma ruszy sama");
	case logic::DeckKind::Off:
		return tr_text("PlayTape.Deck.TapeOff", "Nic nie jest buforowane");
	case logic::DeckKind::SaveFailed:
		return tr_text("PlayTape.Deck.TapeFailed", "Plik nie został zapisany — sprawdź folder i miejsce na dysku");
	case logic::DeckKind::LowDisk:
		return tr_text("PlayTape.Deck.TapeLowDisk", "Mało miejsca — zwolnij je, zanim zabraknie na klipy");
	default:
		return QString();
	}
}

void BufferTape::paint_message(QPainter &painter, const QRectF &strip) const
{
	const QString text = message();
	if (text.isEmpty()) return;
	QFont font = painter.font();
	font.setPixelSize(12);
	font.setWeight(QFont::Bold);
	painter.setFont(font);
	const QString fitted = QFontMetrics(font).elidedText(text, Qt::ElideRight, static_cast<int>(strip.width()) - 16);
	painter.setPen(has_message(m_view.kind) ? theme_color("@text@") : theme_color("@textMuted@"));
	painter.drawText(strip, Qt::AlignCenter, fitted);
}

void BufferTape::paint_idle(QPainter &painter, const QRectF &strip) const
{
	painter.setPen(QPen(theme_color("@strokeHover@"), 1, Qt::DashLine));
	painter.setBrush(theme_color("@surface@"));
	painter.drawRoundedRect(strip.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);
	paint_holes(painter, strip, theme_color("@canvas@"));
}

void BufferTape::paint_strip(QPainter &painter, const QRectF &strip) const
{
	const QColor tone = strip_tone(m_view.kind);
	const int strength = has_message(m_view.kind) ? 120 : 255;
	QLinearGradient fill(strip.topLeft(), strip.topRight());
	fill.setColorAt(0.0, with_alpha(tone, strength / 5));
	fill.setColorAt(1.0, with_alpha(tone, strength));
	painter.setPen(Qt::NoPen);
	painter.setBrush(fill);
	painter.drawRoundedRect(strip, kRadius, kRadius);
	paint_holes(painter, strip, with_alpha(theme_color("@canvas@"), 150));
}

void BufferTape::paint_marks(QPainter &painter, const QRectF &strip) const
{
	if (!m_view.buffering || has_message(m_view.kind)) return;
	const QColor white = theme_color("@text@");
	for (const double at : logic::tape_mark_positions(m_view.mark_ages, m_view.buffer_seconds)) {
		const qreal x = strip.left() + at * (strip.width() - 2);
		painter.fillRect(QRectF(x, strip.top(), 2, strip.height()), white);
		QPainterPath flag;
		flag.moveTo(x + 6, strip.top() + 20);
		flag.lineTo(x + 6, strip.top() + 11);
		flag.lineTo(x + 13, strip.top() + 13);
		flag.lineTo(x + 6, strip.top() + 16);
		painter.setPen(QPen(white, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.setBrush(Qt::NoBrush);
		painter.drawPath(flag);
	}
}

void BufferTape::paint_labels(QPainter &painter, const QRectF &strip) const
{
	QFont font = painter.font();
	font.setFamilies(mono_families());
	font.setPixelSize(10);
	painter.setFont(font);
	const QRectF row(strip.left(), strip.bottom() + 4, strip.width(), 14);
	painter.setPen(theme_color("@textMuted@"));
	const auto ticks = logic::tape_tick_seconds(static_cast<int>(m_view.buffer_seconds));
	for (int i = 0; i < static_cast<int>(ticks.size()); ++i) {
		painter.drawText(row.adjusted(row.width() * i / 4.0, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
				 QString::fromUtf8("−%1 s").arg(ticks[i]));
	}
	painter.setPen(theme_color("@accent@"));
	painter.drawText(row, Qt::AlignRight | Qt::AlignVCenter, tr_text("PlayTape.Deck.Now", "teraz"));
}

void BufferTape::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QRectF strip(0, 0, width(), kStripHeight);
	const bool idle = m_view.kind == logic::DeckKind::Waiting || m_view.kind == logic::DeckKind::Off;
	if (idle) {
		paint_idle(painter, strip);
	} else {
		paint_strip(painter, strip);
		paint_marks(painter, strip);
	}
	paint_message(painter, strip);
	paint_labels(painter, strip);
}

} // namespace playtape::frontend
