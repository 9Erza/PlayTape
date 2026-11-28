#pragma once

// A-01c: Games view (active game card, dashboard, empty state).

#include "core/game_session.hpp"
#include "core/game_profile.hpp"
#include "core/capture_state_manager.hpp"
#include "core/replay_models.hpp"

#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;

namespace playtape::frontend {

class RecentClipCard;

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
	void apply_snapshot(bool active_game, const QString &game_title, const QString &game_exe, uint32_t pid,
			    const QString &duration_str, const QString &profile_name, core::CaptureState capture_state,
			    const QString &capture_details, ReplayState replay_state);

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

private slots:
	void on_method_changed(int index);
	void on_aspect_changed(int index);
	void on_pin_clicked();

private:
	void update_mic_status();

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
	QPushButton *m_game_toggle_replay_btn = nullptr;
	QPushButton *m_save_clip_card_btn = nullptr;
	QPushButton *m_studio_btn = nullptr;
	QPushButton *m_empty_studio_btn = nullptr;
	QPushButton *m_empty_replay_btn = nullptr;

	QFrame *m_game_empty_card = nullptr;
	QLabel *m_game_empty_subtitle = nullptr;
	QLabel *m_hero_badge = nullptr;
	QFrame *m_candidate_row = nullptr;
	QLabel *m_candidate_label = nullptr;

	QLabel *m_game_replay_status_lbl = nullptr;
	QLabel *m_game_encoder_lbl = nullptr;
	QLabel *m_game_hotkey_lbl = nullptr;
	QLabel *m_game_audio_status_lbl = nullptr;
	QLabel *m_game_mic_status_lbl = nullptr;
	QLabel *m_game_smart_status_lbl = nullptr;

	RecentClipCard *m_recent_clip_widget = nullptr;
	bool m_updating_combos = false;
};

} // namespace playtape::frontend
