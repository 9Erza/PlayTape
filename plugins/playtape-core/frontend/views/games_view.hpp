#pragma once
#include "../ui_state_snapshot.hpp"

// A-01c: Games view (active game card, dashboard, empty state).

#include "core/game_session.hpp"
#include "core/game_profile.hpp"
#include "core/capture_state_manager.hpp"
#include "core/replay_models.hpp"

#include <QWidget>

class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace playtape::core {
struct ClipMetadata;
}

namespace playtape::frontend {

class RecentClipCard;
class ClipCover;

class GamesView : public QWidget {
	Q_OBJECT

public:
	explicit GamesView(QWidget *parent = nullptr);

	void set_session(const GameSessionInfo &session, const core::GameProfile &active_profile);
	void set_capture_status(const core::CaptureStatus &cap_status, const core::GameProfile &active_profile);
	void set_replay_state(ReplayState state, uint32_t duration_sec);
	void set_hotkey(uint32_t duration_sec, const QString &hotkey);
	void set_aspect_index(int index);
	void set_smart_status(const QString &text, const QString &style);
	void refresh_recent_clip();
	// A-04b: hide every entry point into Studio while it is an advanced, hidden mode.
	void set_studio_available(bool available);
	// D-01a: an unknown app is in the foreground; empty title hides the question.
	void set_candidate(const QString &title, const QString &exe);
	void apply_snapshot(const UiStateSnapshot &snapshot);
	void apply_snapshot_game(const UiStateSnapshot &snapshot);
	void apply_snapshot_capture(const UiStateSnapshot &snapshot);

signals:
	void save_replay_requested();
	void toggle_replay_requested();
	void open_studio_requested();
	void open_audio_settings_requested();
	void mark_game_requested();
	void ignore_game_requested();
	void open_clips_requested();
	void open_settings_requested();
	void recent_play_requested(const QString &file_path);
	void recent_edit_requested(const QString &file_path);
	void short_clip_requested();
	void mark_moment_requested();
	void open_smart_settings_requested(); // AP-06c

protected:
	void showEvent(QShowEvent *event) override;

private slots:
	void on_method_changed(int index);
	void on_aspect_changed(int index);
	void on_pin_clicked();

private:
	void build_active_card(QWidget *capture);
	void build_capture_controls(QVBoxLayout *active_layout);
	void build_capture_actions(QVBoxLayout *active_layout);
	void build_idle_card(QWidget *capture);
	QFrame *build_buffer_readout();
	void build_idle_actions(QVBoxLayout *empty_layout);
	void build_candidate_row(QVBoxLayout *empty_layout);
	QFrame *build_recent_strip(QWidget *parent);
	void refresh_recent_strip();
	QHBoxLayout *build_tiles(QWidget *parent);
	QFrame *build_details(QWidget *content);
	QFrame *build_integrations(QWidget *parent);
	QHBoxLayout *build_chips(QWidget *details);
	void update_video_chips();
	void update_disk_chip();
	void show_game_audio(const QString &exe);
	void show_game_audio_waiting();
	void show_capture_banner(const QString &message, core::CaptureState state);
	void refresh_integrations();
	void refresh_detected_rows();
	void refresh_smart_rows();
	void refresh_never_rows();
	void refresh_events_rows();
	void note_active_game(const QString &title, const QString &exe);
	void remove_never_recorded(const QString &exe);

	QFrame *m_game_active_card = nullptr;
	QLabel *m_game_title_label = nullptr;
	QLabel *m_game_details_label = nullptr;
	QLabel *m_game_duration_label = nullptr;
	QLabel *m_game_profile_label = nullptr;
	QComboBox *m_game_method_combo = nullptr;
	QComboBox *m_game_aspect_combo = nullptr;
	QPushButton *m_game_pin_btn = nullptr;
	QFrame *m_game_capture_banner = nullptr;
	QLabel *m_game_capture_banner_text = nullptr;
	QPushButton *m_studio_btn = nullptr;
	QPushButton *m_empty_studio_btn = nullptr;

	QFrame *m_game_empty_card = nullptr;
	QLabel *m_game_empty_subtitle = nullptr;
	QLabel *m_hero_badge = nullptr;
	QLabel *m_idle_title = nullptr;
	QLabel *m_buffer_duration = nullptr;
	QLabel *m_buffer_start = nullptr;
	QFrame *m_candidate_row = nullptr;
	QLabel *m_candidate_label = nullptr;

	QPushButton *m_encoder_chip = nullptr;
	QPushButton *m_video_chip = nullptr;
	QPushButton *m_buffer_chip = nullptr;
	QPushButton *m_disk_chip = nullptr;
	QLabel *m_game_audio_status_lbl = nullptr;
	QLabel *m_game_smart_status_lbl = nullptr;

	RecentClipCard *m_recent_clip_widget = nullptr;

	struct StripCard {
		QFrame *card = nullptr;
		ClipCover *thumb = nullptr;
		QLabel *title = nullptr;
		QLabel *meta = nullptr;
		QPushButton *hit = nullptr;
	};

	void fill_strip_card(StripCard &slot, const core::ClipMetadata &clip, const QString &path);
	StripCard m_strip_cards[4];
	QFrame *m_recent_strip = nullptr;
	QLabel *m_edit_tile_sub = nullptr;
	bool m_updating_combos = false;
	// AP-06c: integrations section (detected games, Smart Clips, never-record, today's events)
	QVBoxLayout *m_detected_rows = nullptr;
	QVBoxLayout *m_smart_rows = nullptr;
	QVBoxLayout *m_never_rows = nullptr;
	QVBoxLayout *m_events_rows = nullptr;
	QLabel *m_detected_count_lbl = nullptr;
	QString m_active_game_title;
	QString m_active_game_exe;
};

} // namespace playtape::frontend
