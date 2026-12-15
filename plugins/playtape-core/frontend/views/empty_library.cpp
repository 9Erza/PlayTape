#include "frontend/views/empty_library.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/keycaps.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

// The panel of the three steps, perforated like film.
class FilmStrip final : public QWidget {
public:
	using QWidget::QWidget;
	// The mockup size; a short window shrinks it down to what the cards need.
	QSize sizeHint() const override { return QSize(1136, 336); }
	bool hasHeightForWidth() const override { return false; } // or the wrapped texts set the height

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setPen(QPen(theme_color("@stroke@"), 1));
		painter.setBrush(theme_color("@navigation@"));
		painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
		painter.setPen(Qt::NoPen);
		painter.setBrush(theme_color("@hover@"));
		for (int x = 16; x + 14 < width() - 10; x += 30) {
			painter.drawRoundedRect(x, 12, 14, 9, 2, 2);
			painter.drawRoundedRect(x, height() - 21, 14, 9, 2, 2);
		}
	}
};

// A short, dimmed tape: the buffer filling on its own.
class MiniTape final : public QWidget {
public:
	explicit MiniTape(QWidget *parent) : QWidget(parent) { setFixedHeight(44); }

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		QLinearGradient fill(0, 0, width(), 0);
		QColor tone = theme_color("@accentStrongHover@");
		fill.setColorAt(1.0, tone);
		tone.setAlpha(40);
		fill.setColorAt(0.0, tone);
		painter.setPen(Qt::NoPen);
		painter.setBrush(fill);
		painter.drawRoundedRect(rect(), 6, 6);
		painter.setBrush(theme_color("@canvas@"));
		for (int x = 10; x + 8 < width() - 4; x += 18) {
			painter.drawRoundedRect(x, 5, 8, 4, 1, 1);
			painter.drawRoundedRect(x, height() - 9, 8, 4, 1, 1);
		}
	}
};

QLabel *centred(QWidget *parent, const char *cls, const QString &text)
{
	auto *label = new QLabel(text, parent);
	label->setProperty("class", cls);
	label->setAlignment(Qt::AlignHCenter);
	label->setWordWrap(true);
	return label;
}

// Appends one step card to the strip and returns its text, which may change later.
QLabel *add_step(QHBoxLayout *row, QWidget *art, const QString &title, const QString &body)
{
	auto *card = new QFrame(row->parentWidget());
	card->setProperty("class", "ptStepCard");
	auto *column = new QVBoxLayout(card);
	column->setContentsMargins(20, 16, 20, 16);
	column->setSpacing(10);
	art->setParent(card);
	column->addStretch(1);
	column->addWidget(art, 0, Qt::AlignHCenter);
	column->addSpacing(24);
	column->addWidget(centred(card, "ptStepTitle", title));
	auto *text = centred(card, "ptStepText", body);
	column->addWidget(text);
	column->addStretch(1);
	row->addWidget(card, 1);
	return text;
}

} // namespace

EmptyLibrary::EmptyLibrary(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeEmptyLibrary");
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(12);
	column->addStretch(7);
	column->addWidget(centred(this, "ptEmptyTitle",
				  tr_text("PlayTape.Home.EmptyTitle", "Twoje najlepsze akcje, zawsze pod ręką")));
	column->addWidget(centred(
		this, "ptEmptyText",
		tr_text("PlayTape.Home.EmptyText",
			"Nie musisz pamiętać o nagrywaniu. PlayTape trzyma ostatnie sekundy gry na taśmie.")));
	column->addSpacing(16);
	column->addWidget(build_strip(), 0, Qt::AlignHCenter);
	column->addSpacing(18);
	column->addLayout(build_actions());
	column->addStretch(6);
}

QWidget *EmptyLibrary::build_strip()
{
	auto *strip = new FilmStrip(this);
	strip->setMaximumWidth(1136);
	strip->setMinimumWidth(680);
	auto *row = new QHBoxLayout(strip);
	row->setContentsMargins(16, 34, 16, 34);
	row->setSpacing(16);

	auto *gamepad = new QLabel();
	gamepad->setPixmap(IconHelper::gamepad_icon(64, theme_color("@accent@")).pixmap(64, 64));
	gamepad->setFixedHeight(68);
	add_step(row, gamepad, tr_text("PlayTape.Home.Step1", "1. Uruchom grę"),
		 tr_text("PlayTape.Home.Step1Text", "Steam, Epic, GOG, Ubisoft, EA, Battle.net, Xbox i inne pełnoekranowe."));

	auto *tape = new MiniTape(nullptr);
	tape->setMinimumWidth(260);
	auto *tape_box = new QWidget();
	tape_box->setFixedHeight(68);
	auto *tape_layout = new QVBoxLayout(tape_box);
	tape_layout->setContentsMargins(0, 0, 0, 0);
	tape_layout->addWidget(tape);
	add_step(row, tape_box, tr_text("PlayTape.Home.Step2", "2. Bufor rusza sam"),
		 tr_text("PlayTape.Home.Step2Text",
			 "W tle, sprzętowym enkoderem. Na dysk nic nie trafia, dopóki nie zapiszesz."));

	m_keys = new Keycaps();
	m_keys->setProperty("class", "ptKeycapsBig");
	m_keys->setMinimumHeight(68);
	m_third = add_step(row, m_keys, tr_text("PlayTape.Home.Step3", "3. Naciśnij skrót"), QString());
	return strip;
}

QHBoxLayout *EmptyLibrary::build_actions()
{
	auto *row = new QHBoxLayout();
	row->setSpacing(10);
	row->addStretch(1);
	const QColor ink = theme_color("@text@");
	const auto add = [this, row](const char *name, const char *cls, const QString &text, const QIcon &icon,
				     void (EmptyLibrary::*signal)()) {
		auto *button = new QPushButton(text, this);
		button->setObjectName(name);
		button->setProperty("class", cls);
		button->setIcon(icon);
		button->setCursor(Qt::PointingHandCursor);
		connect(button, &QPushButton::clicked, this, signal);
		row->addWidget(button);
	};
	add("PlayTapeEmptyHotkey", "PlayTapeSecondaryBtn", tr_text("PlayTape.Home.ChangeHotkey", "Zmień skrót"),
	    IconHelper::keyboard_icon(16, ink), &EmptyLibrary::change_hotkey_requested);
	add("PlayTapeEmptyAudio", "PlayTapeSecondaryBtn", tr_text("PlayTape.Home.SetAudio", "Ustaw dźwięk"),
	    IconHelper::audio_lines_icon(16, ink), &EmptyLibrary::audio_settings_requested);
	add("PlayTapeEmptyFolder", "PlayTapeDashboardLink",
	    tr_text("PlayTape.Home.OpenFolder", "Otwórz folder nagrań"),
	    IconHelper::folder_icon(16, theme_color("@accent@")), &EmptyLibrary::open_folder_requested);
	row->addStretch(1);
	return row;
}

void EmptyLibrary::set_capture(const QString &hotkey, uint32_t buffer_seconds)
{
	m_keys->set_combo(hotkey);
	m_third->setText(tr_text("PlayTape.Home.Step3Text",
				 "Klip z ostatnich %1 s trafia do biblioteki. Długość i skrót zmienisz w Ustawieniach.")
				 .arg(buffer_seconds));
}

} // namespace playtape::frontend
