#include "frontend/capture_deck.hpp"

#include "frontend/buffer_tape.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/keycaps.hpp"
#include "frontend/pt_style.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/workspace_theme.hpp"

#include <QBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>

namespace playtape::frontend {

namespace {

QPushButton *make_button(QWidget *parent, const char *name, const char *classes)
{
	auto *button = new QPushButton(parent);
	button->setObjectName(name);
	button->setProperty("class", classes);
	button->setCursor(Qt::PointingHandCursor);
	button->setIconSize(QSize(16, 16));
	return button;
}

// Label and tooltip stay in step; an icon-only button keeps the label for screen readers.
void set_button_text(QPushButton *button, const QString &text, bool icon_only)
{
	button->setText(icon_only ? QString() : text);
	button->setToolTip(text);
	button->setAccessibleName(text);
}

} // namespace

CaptureDeck::CaptureDeck(QWidget *parent) : QFrame(parent)
{
	setObjectName("PlayTapeDeck");
	build();
	set_compact(false);
}

void CaptureDeck::build()
{
	auto *row = new QHBoxLayout(this);
	row->setSpacing(8);

	m_status = new QWidget(this);
	auto *grid = new QGridLayout(m_status);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setHorizontalSpacing(10);
	grid->setVerticalSpacing(4);
	m_dot = new QLabel(m_status);
	m_dot->setFixedSize(8, 8);
	m_title = new QLabel(m_status);
	m_title->setObjectName("PlayTapeDeckTitle");
	m_detail = new QLabel(m_status);
	m_detail->setObjectName("PlayTapeDeckDetail");
	grid->addWidget(m_dot, 0, 0, Qt::AlignVCenter);
	grid->addWidget(m_title, 0, 1);
	grid->addWidget(m_detail, 1, 1);
	row->addWidget(m_status);

	m_tape = new BufferTape(this);
	row->addWidget(m_tape, 1, Qt::AlignVCenter);
	m_spacer = new QWidget(this);
	row->addWidget(m_spacer, 1);

	m_keys = new Keycaps(this);
	row->addWidget(m_keys, 0, Qt::AlignVCenter);
	m_primary = make_button(this, "PlayTapeDeckSave", "PlayTapePrimaryBtn");
	connect(m_primary, &QPushButton::clicked, this, &CaptureDeck::on_primary_clicked);
	row->addWidget(m_primary, 0, Qt::AlignVCenter);
	m_folder = make_button(this, "PlayTapeDeckFolder", "PlayTapeWarnBtn");
	set_button_text(m_folder, tr_text("PlayTape.Recent.Folder", "Otwórz folder"), false);
	m_folder->setIcon(IconHelper::folder_icon(16, theme_color("@text@")));
	connect(m_folder, &QPushButton::clicked, this, &CaptureDeck::open_folder_requested);
	row->addWidget(m_folder, 0, Qt::AlignVCenter);
	m_record = make_button(this, "PlayTapeDeckRecord", "PlayTapeSecondaryBtn");
	connect(m_record, &QPushButton::clicked, this, &CaptureDeck::record_requested);
	row->addWidget(m_record, 0, Qt::AlignVCenter);
	m_buffer = make_button(this, "PlayTapeDeckBuffer", "PlayTapeIconBtn");
	connect(m_buffer, &QPushButton::clicked, this, &CaptureDeck::buffer_toggle_requested);
	row->addWidget(m_buffer, 0, Qt::AlignVCenter);

	m_more = new QToolButton(this);
	m_more->setObjectName("PlayTapeDeckMore");
	m_more->setIcon(IconHelper::more_vert_icon(16, theme_color("@textMuted@")));
	m_more->setPopupMode(QToolButton::InstantPopup);
	m_more->setCursor(Qt::PointingHandCursor);
	const QString more = tr_text("PlayTape.Ws.MenuTip", "Opcje nagrywania i akcje aplikacji");
	m_more->setToolTip(more);
	m_more->setAccessibleName(more);
	row->addWidget(m_more, 0, Qt::AlignVCenter);
}

void CaptureDeck::set_menu(QMenu *menu)
{
	m_more->setMenu(menu);
}

void CaptureDeck::set_compact(bool compact)
{
	m_compact = compact;
	setFixedHeight(compact ? kCompactHeight : kFullHeight);
	layout()->setContentsMargins(24, 0, compact ? 12 : 24, 0);
	m_tape->setVisible(!compact);
	m_spacer->setVisible(compact);

	// Full deck: two lines in a fixed column before the tape. Compact: one line.
	auto *grid = static_cast<QGridLayout *>(m_status->layout());
	grid->removeWidget(m_detail);
	grid->addWidget(m_detail, compact ? 0 : 1, compact ? 2 : 1);
	m_status->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	m_status->setMinimumWidth(compact ? 0 : 260);
	m_status->setMaximumWidth(compact ? QWIDGETSIZE_MAX : 260);
	apply();
}

const char *CaptureDeck::tone() const
{
	if (m_view.recording) return "ptDot ptDotRec";
	switch (m_view.kind) {
	case logic::DeckKind::Buffering:
		return "ptDot ptDotOk";
	case logic::DeckKind::Saving:
		return "ptDot ptDotBusy";
	case logic::DeckKind::SaveFailed:
		return "ptDot ptDotErr";
	case logic::DeckKind::LowDisk:
		return "ptDot ptDotWarn";
	default:
		return "ptDot";
	}
}

QString CaptureDeck::headline() const
{
	if (m_view.recording) {
		return tr_text("PlayTape.Deck.Recording", "Nagrywanie %1").arg(m_view.recording_time);
	}
	switch (m_view.kind) {
	case logic::DeckKind::Buffering:
		return tr_text("PlayTape.Deck.Buffering", "Bufor aktywny");
	case logic::DeckKind::Waiting:
		return tr_text("PlayTape.Header.StatusReady", "Czeka na grę");
	case logic::DeckKind::Saving:
		return tr_text("PlayTape.ReplayStatus.Saving", "Zapisywanie klipu…");
	case logic::DeckKind::SaveFailed:
		return tr_text("PlayTape.Deck.SaveFailed", "Zapis nieudany");
	case logic::DeckKind::LowDisk:
		return tr_text("PlayTape.Deck.LowDisk", "Mało miejsca na dysku");
	default:
		return tr_text("PlayTape.Header.StatusOff", "Bufor wyłączony");
	}
}

QString CaptureDeck::recording_detail() const
{
	if (!m_view.buffering) return tr_text("PlayTape.Header.StatusOff", "Bufor wyłączony");
	return tr_text("PlayTape.Deck.AlsoBuffering", "Bufor też aktywny · %1 s").arg(m_view.buffer_seconds);
}

QString CaptureDeck::detail() const
{
	if (m_view.recording) return recording_detail();
	switch (m_view.kind) {
	case logic::DeckKind::Waiting:
		return tr_text("PlayTape.Deck.StartsItself", "Bufor włączy się sam");
	case logic::DeckKind::Off:
		return tr_text("PlayTape.ReplayStatus.AutoOff", "Auto-replay wyłączony");
	case logic::DeckKind::SaveFailed:
		return tr_text("PlayTape.Deck.StillBuffering", "Bufor działa dalej");
	case logic::DeckKind::LowDisk:
		return tr_text("PlayTape.Deck.Free", "Wolne %1").arg(m_view.free_space);
	default: {
		const QString window = tr_text("PlayTape.Deck.LastSeconds", "ostatnie %1 s").arg(m_view.buffer_seconds);
		return m_view.game.isEmpty() ? window : m_view.game + QString::fromUtf8(" · ") + window;
	}
	}
}

void CaptureDeck::apply_status()
{
	set_pt_class(m_dot, tone());
	const char *title_class = "ptDeckTitle";
	if (m_view.kind == logic::DeckKind::SaveFailed && !m_view.recording) title_class = "ptDeckTitle ptErrText";
	if (m_view.kind == logic::DeckKind::LowDisk && !m_view.recording) title_class = "ptDeckTitle ptWarnText";
	set_pt_class(m_title, title_class);
	m_title->setText(headline());
	m_detail->setText(detail());
}

void CaptureDeck::apply_primary()
{
	using logic::DeckKind;
	const QColor on_accent = theme_color("@text@");
	QString text = tr_text("PlayTape.Tray.Save", "Zapisz powtórkę");
	QIcon icon = IconHelper::scissors_icon(16, on_accent);
	bool enabled = m_view.buffering;
	if (m_view.kind == DeckKind::Off) {
		text = tr_text("PlayTape.Deck.EnableBuffer", "Włącz bufor");
		icon = IconHelper::play_icon(16, on_accent);
		enabled = m_view.toggle_enabled;
	} else if (m_view.kind == DeckKind::Saving) {
		text = tr_text("PlayTape.Header.StatusSaving", "Zapisywanie…");
		enabled = false;
	} else if (m_view.kind == DeckKind::SaveFailed) {
		text = tr_text("PlayTape.Deck.Retry", "Spróbuj ponownie");
		icon = IconHelper::refresh_icon(16, on_accent);
	}
	set_button_text(m_primary, text, false);
	m_primary->setIcon(icon);
	m_primary->setEnabled(enabled);

	const bool saves = m_view.kind != DeckKind::Off && m_view.kind != DeckKind::SaveFailed;
	m_keys->set_combo(m_view.save_hotkey);
	m_keys->setVisible(saves && !m_view.save_hotkey.isEmpty());
}

void CaptureDeck::apply_record()
{
	const bool recording = m_view.recording;
	const QColor icon_color = theme_color(recording ? "@record@" : "@text@");
	set_button_text(m_record,
			recording ? tr_text("PlayTape.Header.StopRecording", "Zatrzymaj nagrywanie")
				  : tr_text("PlayTape.Header.Record", "Nagrywaj"),
			m_compact);
	// The full deck has room for the short word only; the tooltip keeps the full action.
	if (recording && !m_compact) m_record->setText(tr_text("PlayTape.Deck.Stop", "Zatrzymaj"));
	m_record->setIcon(recording ? IconHelper::stop_icon(16, icon_color) : IconHelper::record_icon(16, icon_color));
	const char *idle_class = m_compact ? "PlayTapeIconBtn" : "PlayTapeSecondaryBtn";
	set_pt_class(m_record, recording ? "PlayTapeDangerBtn" : idle_class);
}

// Buffer power button and, when space runs out, the way to the folder.
void CaptureDeck::apply_buffer()
{
	set_button_text(m_buffer,
			m_view.buffering ? tr_text("PlayTape.Games.StopReplay", "Zatrzymaj Replay")
					 : tr_text("PlayTape.Deck.EnableBuffer", "Włącz bufor"),
			true);
	m_buffer->setIcon(IconHelper::power_icon(16, theme_color(m_view.buffering ? "@success@" : "@textMuted@")));
	m_buffer->setEnabled(m_view.toggle_enabled);
	// With the buffer off the primary button already is "Włącz bufor".
	m_buffer->setVisible(m_view.kind != logic::DeckKind::Off);
	m_folder->setVisible(!m_compact && m_view.kind == logic::DeckKind::LowDisk);
}

void CaptureDeck::set_view(const CaptureView &view)
{
	if (view == m_view) return; // the status timer asks once a second; nothing to redraw
	m_view = view;
	apply();
}

void CaptureDeck::apply()
{
	apply_status();
	m_tape->set_view(m_view);
	apply_primary();
	apply_record();
	apply_buffer();
}

void CaptureDeck::on_primary_clicked()
{
	if (m_view.kind == logic::DeckKind::Off) {
		emit buffer_toggle_requested();
	} else {
		emit save_requested();
	}
}

} // namespace playtape::frontend
