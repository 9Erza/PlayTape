#pragma once

// The column next to the cover on the Start page. With a game: who is being captured, the recording,
// the clips of this session and the quick actions. Without one: what happens next and the games
// already in the library.

#include "frontend/capture_view.hpp"
#include "frontend/views/dashboard_widgets.hpp"

#include <QFrame>
#include <QList>

class QLabel;
class QPushButton;

namespace playtape::frontend {

class Keycaps;

// Everything about the running game the Start page needs; filled by the workspace.
struct SessionInfo {
	bool active = false;
	QString game;
	QString source;       // "Steam"
	QString exe;
	QString icon_path;
	qint64 seconds = 0;   // session length
	bool auto_replay = true;
	QString candidate;    // unknown app waiting for "is this a game?"
	QString candidate_exe;
	QString short_hotkey;
	QString mark_hotkey;
	int short_seconds = 30;
};

class SessionPanel final : public QFrame {
	Q_OBJECT

public:
	explicit SessionPanel(QWidget *parent = nullptr);

	void set_state(const SessionInfo &session, const CaptureView &capture);
	void set_clips(const QList<TileData> &session_clips, int session_total, const QList<TileData> &games);
	void set_quick_actions_visible(bool visible);

signals:
	void play_requested(const QString &path);
	void library_requested();
	void games_requested();
	void short_clip_requested();
	void mark_moment_requested();

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	void build_header();
	void build_recording_card();
	void build_session_block();
	void build_waiting_block();
	QPushButton *build_quick_row(const char *name, const QIcon &icon, Keycaps **keys, QLabel **label);
	void fit_rows();

	SessionInfo m_session;
	CaptureView m_capture;
	bool m_quick_visible = true;

	QLabel *m_icon = nullptr;
	QLabel *m_title = nullptr;
	QLabel *m_subtitle = nullptr;
	QFrame *m_recording = nullptr;
	QLabel *m_recording_time = nullptr;
	QLabel *m_recording_meta = nullptr;

	QWidget *m_session_block = nullptr;
	QLabel *m_session_heading = nullptr;
	QList<ClipTile *> m_clip_rows;
	int m_clip_count = 0;
	QFrame *m_quick = nullptr;
	QPushButton *m_short = nullptr;
	QLabel *m_short_label = nullptr;
	Keycaps *m_short_keys = nullptr;
	Keycaps *m_mark_keys = nullptr;

	QWidget *m_waiting_block = nullptr;
	QLabel *m_games_heading = nullptr;
	QList<ClipTile *> m_game_rows;
	int m_game_count = 0;
	QLabel *m_note = nullptr;
};

} // namespace playtape::frontend
