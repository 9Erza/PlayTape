#include "frontend/views/session_panel.hpp"

#include "frontend/icon_helper.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/keycaps.hpp"
#include "frontend/views/clip_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QLabel *make_label(QWidget *parent, const char *cls, bool wraps = false)
{
	auto *label = new QLabel(parent);
	label->setProperty("class", cls);
	label->setTextFormat(Qt::PlainText);
	label->setWordWrap(wraps);
	label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	return label;
}

QFrame *make_divider(QWidget *parent)
{
	auto *line = new QFrame(parent);
	line->setProperty("class", "ptDivider");
	line->setFixedHeight(1);
	return line;
}

// Fills the square; a wide picture is cropped in the middle instead of letterboxed.
QPixmap square_icon(const QPixmap &source, int side)
{
	const QPixmap filled = source.scaled(side, side, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
	return filled.copy((filled.width() - side) / 2, (filled.height() - side) / 2, side, side);
}

// "42:17" or "1:02:03".
QString session_length(qint64 seconds)
{
	const QString tail = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
	const QString minutes = QString::number(seconds / 60 % 60);
	if (seconds < 3600) return minutes + QLatin1Char(':') + tail;
	return QString::number(seconds / 3600) + QLatin1Char(':') + minutes.rightJustified(2, QLatin1Char('0')) +
	       QLatin1Char(':') + tail;
}

} // namespace

SessionPanel::SessionPanel(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeSessionPanel");
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(20, 20, 20, 16);
	layout->setSpacing(14);
	build_header();
	layout->addWidget(make_divider(this));
	build_recording_card();
	build_session_block();
	build_waiting_block();
}

void SessionPanel::build_header()
{
	auto *row = new QHBoxLayout();
	row->setSpacing(12);
	m_icon = new QLabel(this);
	m_icon->setFixedSize(40, 40);
	m_icon->setAlignment(Qt::AlignCenter);
	m_icon->setProperty("class", "ptGameIcon");
	row->addWidget(m_icon, 0, Qt::AlignTop);
	auto *texts = new QVBoxLayout();
	texts->setSpacing(2);
	m_title = make_label(this, "ptPanelTitle");
	m_title->setObjectName("PlayTapeSessionTitle");
	texts->addWidget(m_title);
	m_subtitle = make_label(this, "ptPanelSub", true);
	texts->addWidget(m_subtitle);
	row->addLayout(texts, 1);
	static_cast<QVBoxLayout *>(layout())->addLayout(row);
}

void SessionPanel::build_recording_card()
{
	m_recording = new QFrame(this);
	m_recording->setObjectName("PlayTapeRecCard");
	auto *grid = new QGridLayout(m_recording);
	grid->setContentsMargins(12, 10, 12, 10);
	grid->setHorizontalSpacing(8);
	grid->setVerticalSpacing(4);
	auto *dot = new QLabel(m_recording);
	dot->setProperty("class", "ptDot ptDotRec");
	dot->setFixedSize(8, 8);
	grid->addWidget(dot, 0, 0, Qt::AlignVCenter);
	auto *title = new QLabel(tr_text("PlayTape.Home.SessionRecording", "Nagrywanie sesji"), m_recording);
	title->setProperty("class", "ptRecTitle");
	grid->addWidget(title, 0, 1);
	m_recording_time = new QLabel(m_recording);
	m_recording_time->setProperty("class", "ptMonoStrong");
	grid->addWidget(m_recording_time, 0, 2, Qt::AlignRight);
	m_recording_meta = make_label(m_recording, "ptMonoMuted");
	grid->addWidget(m_recording_meta, 1, 0, 1, 3);
	grid->setColumnStretch(1, 1);
	layout()->addWidget(m_recording);
	m_recording->hide();
}

QPushButton *SessionPanel::build_quick_row(const char *name, const QIcon &icon, Keycaps **keys, QLabel **label)
{
	auto *button = new QPushButton(m_quick);
	button->setObjectName(name);
	button->setProperty("class", "ptQuickRow");
	button->setCursor(Qt::PointingHandCursor);
	button->setMinimumHeight(40);
	auto *row = new QHBoxLayout(button);
	row->setContentsMargins(4, 0, 0, 0);
	row->setSpacing(10);
	auto *glyph = new QLabel(button);
	glyph->setPixmap(icon.pixmap(16, 16));
	row->addWidget(glyph);
	*label = make_label(button, "ptQuickLabel");
	row->addWidget(*label, 1);
	*keys = new Keycaps(button);
	row->addWidget(*keys, 0, Qt::AlignVCenter);
	for (QWidget *child : button->findChildren<QWidget *>()) child->setAttribute(Qt::WA_TransparentForMouseEvents);
	return button;
}

void SessionPanel::build_session_block()
{
	m_session_block = new QWidget(this);
	auto *column = new QVBoxLayout(m_session_block);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(12);
	m_session_heading = make_label(m_session_block, "ptSectionLabel");
	column->addWidget(m_session_heading);
	for (int i = 0; i < 3; ++i) {
		auto *tile = new ClipTile(ClipTile::Look::Row, m_session_block);
		connect(tile, &QAbstractButton::clicked, this, [this, tile]() { emit play_requested(tile->data().path); });
		column->addWidget(tile);
		m_clip_rows << tile;
	}
	column->addStretch(1);

	m_quick = new QFrame(m_session_block);
	auto *quick = new QVBoxLayout(m_quick);
	quick->setContentsMargins(0, 0, 0, 0);
	quick->setSpacing(4);
	quick->addWidget(make_divider(m_quick));
	const QColor accent = theme_color("@accent@");
	m_short = build_quick_row("PlayTapeTileShortClip", IconHelper::zap_icon(16, accent), &m_short_keys,
				  &m_short_label);
	connect(m_short, &QPushButton::clicked, this, &SessionPanel::short_clip_requested);
	quick->addWidget(m_short);
	QLabel *mark_label = nullptr;
	auto *mark = build_quick_row("PlayTapeTileMarkMoment", IconHelper::flag_icon(16, accent), &m_mark_keys,
				     &mark_label);
	mark_label->setText(tr_text("PlayTape.Hotkeys.MarkMoment", "Oznacz moment"));
	mark->setAccessibleName(mark_label->text());
	connect(mark, &QPushButton::clicked, this, &SessionPanel::mark_moment_requested);
	quick->addWidget(mark);
	column->addWidget(m_quick);
	layout()->addWidget(m_session_block);
}

void SessionPanel::build_waiting_block()
{
	m_waiting_block = new QWidget(this);
	auto *column = new QVBoxLayout(m_waiting_block);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(8);
	m_games_heading = make_label(m_waiting_block, "ptSectionLabel");
	m_games_heading->setText(tr_text("PlayTape.Home.YourGames", "Twoje gry w bibliotece"));
	column->addWidget(m_games_heading);
	for (int i = 0; i < 4; ++i) {
		auto *tile = new ClipTile(ClipTile::Look::Game, m_waiting_block);
		connect(tile, &QAbstractButton::clicked, this, &SessionPanel::library_requested);
		column->addWidget(tile);
		m_game_rows << tile;
	}
	column->addStretch(1);
	m_note = make_label(m_waiting_block, "ptPanelSub", true);
	m_note->setText(tr_text("PlayTape.Home.UnknownGames",
				"Gry spoza launchera? Gdy coś działa na pełnym ekranie, zapytam, czy to gra."));
	column->addWidget(m_note);
	auto *games = new QPushButton(tr_text("PlayTape.Home.GamesAndDetection", "Gry i wykrywanie"), m_waiting_block);
	games->setObjectName("PlayTapeSessionGames");
	games->setProperty("class", "PlayTapeSecondaryBtn");
	games->setIcon(IconHelper::gamepad_icon(16, theme_color("@text@")));
	connect(games, &QPushButton::clicked, this, &SessionPanel::games_requested);
	column->addWidget(games);
	layout()->addWidget(m_waiting_block);
}

void SessionPanel::set_state(const SessionInfo &session, const CaptureView &capture)
{
	m_session = session;
	m_capture = capture;
	m_session_block->setVisible(session.active);
	m_waiting_block->setVisible(!session.active);
	m_icon->setVisible(session.active);
	set_pt_class(m_subtitle, session.active ? "ptPanelSub" : "ptPanelBody");
	if (session.active) {
		const QPixmap icon(session.icon_path);
		m_icon->setPixmap(icon.isNull() ? IconHelper::gamepad_icon(22, theme_color("@accent@")).pixmap(22, 22)
						: square_icon(icon, 40));
		m_title->setText(session.game);
		m_title->setToolTip(session.game);
		m_subtitle->setText(dotted({session.source,
					    tr_text("PlayTape.Home.SessionLength", "sesja %1").arg(session_length(session.seconds)),
					    tr_text("PlayTape.Home.ProcessAudio", "dźwięk gry z procesu")}));
		m_subtitle->setToolTip(session.exe);
	} else {
		m_title->setText(session.auto_replay ? tr_text("PlayTape.Header.StatusReady", "Czeka na grę")
						     : tr_text("PlayTape.Home.NoGame", "Brak aktywnej gry"));
		m_subtitle->setText(
			session.auto_replay
				? tr_text("PlayTape.Home.WaitingText",
					  "Uruchom grę, a bufor powtórek włączy się sam. PlayTape rozpoznaje gry ze Steam, "
					  "Epic, GOG, Ubisoft Connect, EA app, Battle.net i Xbox.")
				: tr_text("PlayTape.Home.AutoOffText",
					  "Auto-replay jest wyłączony. Bufor włączysz przyciskiem w pasku na dole."));
		m_subtitle->setToolTip(QString());
	}

	m_recording->setVisible(capture.recording);
	m_recording_time->setText(capture.recording_time);
	m_recording_meta->setText(dotted({capture.recording_size, capture.video}));

	m_short_label->setText(
		tr_text("PlayTape.Home.ShortClipRow", "Krótki klip · ostatnie %1 s").arg(session.short_seconds));
	m_short->setAccessibleName(m_short_label->text());
	m_short->setEnabled(capture.buffering);
	m_short_keys->set_combo(session.short_hotkey);
	m_mark_keys->set_combo(session.mark_hotkey);
	fit_rows();
}

void SessionPanel::set_clips(const QList<TileData> &session_clips, int session_total, const QList<TileData> &games)
{
	m_session_heading->setText(session_total > 0
					   ? tr_text("PlayTape.Home.SessionClips", "Klipy z tej sesji · %1").arg(session_total)
					   : tr_text("PlayTape.Home.NoSessionClips", "Z tej sesji nie ma jeszcze klipów"));
	m_clip_count = qMin(static_cast<int>(session_clips.size()), static_cast<int>(m_clip_rows.size()));
	for (int i = 0; i < m_clip_count; ++i) m_clip_rows[i]->set_data(session_clips[i]);
	m_game_count = qMin(static_cast<int>(games.size()), static_cast<int>(m_game_rows.size()));
	for (int i = 0; i < m_game_count; ++i) m_game_rows[i]->set_data(games[i]);
	m_games_heading->setVisible(m_game_count > 0);
	fit_rows();
}

void SessionPanel::set_quick_actions_visible(bool visible)
{
	m_quick_visible = visible;
	fit_rows();
}

// Shows as many rows as the panel height holds, so nothing is squeezed or cut off.
void SessionPanel::fit_rows()
{
	m_quick->setVisible(m_quick_visible);
	// Header and heading, quick actions, recording card; a row is 63 px plus 12 px spacing.
	const int taken = 134 + (m_quick_visible ? 112 : 0) + (m_capture.recording ? 76 : 0);
	const int clips = qBound(0, (height() - taken + 12) / 75, m_clip_count);
	for (int i = 0; i < m_clip_rows.size(); ++i) m_clip_rows[i]->setVisible(i < clips);

	const int games = qBound(0, (height() - 260 - (m_capture.recording ? 76 : 0)) / 52, m_game_count);
	for (int i = 0; i < m_game_rows.size(); ++i) m_game_rows[i]->setVisible(i < games);
	m_note->setVisible(height() >= 440 && !m_capture.recording);
}

void SessionPanel::resizeEvent(QResizeEvent *event)
{
	QFrame::resizeEvent(event);
	fit_rows();
}

} // namespace playtape::frontend
