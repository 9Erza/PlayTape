#pragma once

#include <QObject>
#include <QString>
#include <QSystemTrayIcon>
#include <string>
#include <chrono>

namespace playtape::core {

class NotificationManager : public QObject {
	Q_OBJECT

public:
	static NotificationManager &instance();

	void set_tray_icon(QSystemTrayIcon *trayIcon);

	// Notification triggers
	void notify_replay_saved(const std::string &game_title, int duration_sec, const std::string &file_path);
	void notify_smart_clip_saved(const std::string &description, const std::string &file_path);
	void notify_replay_error(const std::string &error_msg);
	void notify_low_disk(uint64_t free_mb, const std::string &folder_path);
	void notify_capture_lost(const std::string &game_title);
	void notify_capture_fallback(const std::string &game_title);

	// Periodic check for recording drive capacity
	void check_disk_space(const std::string &recordings_path);

	const std::string &last_saved_clip_path() const { return m_last_saved_clip_path; }

signals:
	void notification_clicked(const QString &action_type, const QString &target_path);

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

	std::chrono::steady_clock::time_point m_last_disk_warn_time{};
	std::chrono::steady_clock::time_point m_last_error_warn_time{};
};

} // namespace playtape::core
