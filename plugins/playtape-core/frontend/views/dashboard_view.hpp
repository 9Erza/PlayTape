#pragma once

// The Start page: the newest clip, the running session and the recent clips; before the first clip
// the three-step introduction. Presenter only: actions are signals for the workspace.

#include "frontend/views/session_panel.hpp"

#include <QList>
#include <QWidget>

#include <vector>

class QHBoxLayout;
class QLabel;
class QProcess;
class QPushButton;
class QStackedWidget;

namespace playtape::core {
struct ClipMetadata;
}

namespace playtape::frontend {

class EmptyLibrary;

class DashboardView final : public QWidget {
	Q_OBJECT

public:
	explicit DashboardView(QWidget *parent = nullptr);

	void set_state(const SessionInfo &session, const CaptureView &capture);
	// Reads the clip library again: after a save, a delete or a new thumbnail.
	void refresh_clips();
	bool has_clips() const;
	// --ui-tour: the introduction of an empty library, without touching the clips.
	void show_empty_for_tour();

signals:
	void play_requested(const QString &path);
	void trim_requested(const QString &path);
	void share_requested(const QString &path);
	void library_requested();
	void games_requested();
	void short_clip_requested();
	void mark_moment_requested();
	void mark_game_requested();
	void ignore_game_requested();
	void hotkey_settings_requested();
	void audio_settings_requested();
	void open_folder_requested();

protected:
	void resizeEvent(QResizeEvent *event) override;
	void showEvent(QShowEvent *event) override;

private:
	void build_candidate_bar();
	QWidget *build_library_page();
	QHBoxLayout *build_recent_heading(QWidget *page);
	void connect_parts();
	void show_hero(const core::ClipMetadata &clip);
	void show_recent(const std::vector<core::ClipMetadata> &clips);
	void add_recent_tiles(const std::vector<core::ClipMetadata> &clips, qint64 before);
	qint64 session_start() const;
	bool saving_in_session_panel() const;
	void show_session_clips(const std::vector<core::ClipMetadata> &clips);
	void request_poster(const core::ClipMetadata &clip);
	void fit_layout();

	SessionInfo m_session;
	CaptureView m_capture;
	bool m_stale = true;

	QFrame *m_candidate_bar = nullptr;
	QLabel *m_candidate_label = nullptr;
	QStackedWidget *m_pages = nullptr;
	QWidget *m_library_page = nullptr;
	EmptyLibrary *m_empty = nullptr;
	HeroCard *m_hero = nullptr;
	SessionPanel *m_panel = nullptr;
	QList<ClipTile *> m_tiles;
	int m_tile_count = 0;

	QProcess *m_poster_job = nullptr;
	QString m_poster_for;  // clip the large cover was extracted from
	QString m_poster_path;
	QString m_hero_title;
	QString m_hero_meta;
};

} // namespace playtape::frontend
