#pragma once

#include <QObject>
#include <QString>
#include <QSystemTrayIcon>
#include <string>
#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

class QSoundEffect;

namespace playtape::core {

class NotificationManager : public QObject {
	Q_OBJECT

public:
	static NotificationManager &instance();

	void set_tray_icon(QSystemTrayIcon *trayIcon);
	void set_test_mode(bool test_mode) { m_test_mode = test_mode; }

	// UX-01: short confirmation/error sounds (also used by the "Test" button in Settings).
	void play_saved_sound(bool force = false);
	void play_error_sound(bool force = false);

	// Notification triggers
	void notify_replay_saved(const std::string &game_title, int duration_sec, const std::string &file_path);
	void notify_smart_clip_saved(const std::string &description, const std::string &file_path);
	void notify_replay_error(const std::string &error_msg);
	void notify_output_error(const QString &message);
	void notify_low_disk(uint64_t free_mb, const std::string &folder_path);
	void notify_capture_lost(const std::string &game_title);
	void notify_capture_fallback(const std::string &game_title);
	// REL-04: a newer release exists; clicking opens the release page.
	void notify_update_available(const std::string &version, const std::string &url);
	// UX-13: in-game toast confirming the "mark the moment" hotkey.
	void request_marked_toast();

	// S-01: game session bookkeeping for the end-of-session summary notification.
	void session_started(const std::string &game_name);
	void session_ended(const std::string &game_name, int64_t duration_sec);
	int session_clip_count() const { return m_session_clips; }
	// N-01: how many failed replay saves were reported (tests).
	int replay_error_count() const { return m_replay_errors; }
	// N-02: how many "capture lost" notifications were requested (tests).
	int capture_lost_count() const { return m_capture_lost; }

	// Periodic check for recording drive capacity
	void check_disk_space(const std::string &recordings_path);
	// L-13: free bytes for the caller on the volume of a UTF-8 path ("" = temp folder); empty on error.
	static std::optional<uint64_t> free_disk_bytes(const std::string &utf8_path);
	// Tests: the post-save low-disk balloon is debounced to once per 10 minutes.
	void reset_low_disk_debounce_for_test() { m_last_disk_warn_time = {}; }

	// R-08: warns before the first save when the recordings drive cannot hold a few replays.
	// Checked once per game process; later calls for the same session do nothing.
	void check_session_disk_space(uint32_t pid, uint64_t creation_time);
	struct DiskBudget {
		uint64_t free_bytes = 0;
		uint64_t required_bytes = 0;
	};
	// Decision part of the check (also used by tests). Returns true when it warned.
	bool warn_session_disk_space(uint32_t pid, uint64_t creation_time, const DiskBudget &disk,
				     const std::string &folder_path);

	const std::string &last_saved_clip_path() const { return m_last_saved_clip_path; }

signals:
	void notification_clicked(const QString &action_type, const QString &target_path);
	// UX-12: text for the in-game "clip saved" toast (shown by the frontend).
	void toast_requested(const QString &text);

private slots:
	void on_tray_message_clicked();

private:
	NotificationManager();
	~NotificationManager() override = default;

	NotificationManager(const NotificationManager &) = delete;
	NotificationManager &operator=(const NotificationManager &) = delete;

	QSystemTrayIcon *m_tray_icon = nullptr;
	std::string m_last_saved_clip_path;
	std::string m_last_notification_type;
	std::string m_session_game;
	int m_session_clips = 0;
	int m_replay_errors = 0;
	int m_capture_lost = 0;
	uint64_t m_session_bytes = 0;
	void count_session_clip(const std::string &file_path);
	void request_saved_toast(const std::string &game_title, int duration_sec);
	bool m_test_mode = false;
	QSoundEffect *m_saved_sound = nullptr;
	QSoundEffect *m_error_sound = nullptr;
	void play_sound(QSoundEffect *&effect, bool enabled);

	bool tray_visible() const;
	// What a click on the last tray balloon opens.
	void set_click_action(const char *type, const std::string &target);
	void show_balloon(const QString &title, const QString &message, QSystemTrayIcon::MessageIcon icon,
			  int milliseconds);
	void request_toast(ushort glyph, const QString &text);
	void announce_low_session_disk(const QString &message, const std::string &folder_path);

	std::chrono::steady_clock::time_point m_last_disk_warn_time{};
	std::set<std::pair<uint32_t, uint64_t>> m_disk_checked_sessions; // R-08: (pid, creation time)
	std::chrono::steady_clock::time_point m_last_error_warn_time{};
};

} // namespace playtape::core
