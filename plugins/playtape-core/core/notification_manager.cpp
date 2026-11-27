#include "notification_manager.hpp"
#include "logger.hpp"
#include "config.hpp"
#include <obs-module.h>
#include <util/bmem.h>
#include <QSoundEffect>
#include <QUrl>
#include <windows.h>
#include <algorithm>
#include <filesystem>

namespace playtape::core {

NotificationManager &NotificationManager::instance()
{
	static NotificationManager s_instance;
	return s_instance;
}

NotificationManager::NotificationManager()
	: QObject(nullptr)
{
}

void NotificationManager::set_tray_icon(QSystemTrayIcon *trayIcon)
{
	if (m_tray_icon) {
		disconnect(m_tray_icon, &QSystemTrayIcon::messageClicked, this, &NotificationManager::on_tray_message_clicked);
	}

	m_tray_icon = trayIcon;

	if (m_tray_icon) {
		connect(m_tray_icon, &QSystemTrayIcon::messageClicked, this, &NotificationManager::on_tray_message_clicked);
	}
}

void NotificationManager::ensure_sounds()
{
	auto load = [](QSoundEffect *effect, const char *file) {
		if (!effect || !effect->source().isEmpty()) {
			return;
		}
		char *path = obs_module_file(file);
		if (path) {
			effect->setSource(QUrl::fromLocalFile(QString::fromUtf8(path)));
			bfree(path);
		}
	};

	if (!m_saved_sound) {
		m_saved_sound = new QSoundEffect(this);
	}
	if (!m_error_sound) {
		m_error_sound = new QSoundEffect(this);
	}
	load(m_saved_sound, "sounds/saved.wav");
	load(m_error_sound, "sounds/error.wav");
}

void NotificationManager::play_saved_sound(bool force)
{
	if (m_test_mode) {
		return;
	}
	const auto &cfg = Config::instance().data();
	if (!force && !cfg.sound_on_save) {
		return;
	}

	ensure_sounds();
	if (!m_saved_sound || m_saved_sound->source().isEmpty()) {
		return;
	}
	m_saved_sound->setVolume(std::clamp(cfg.sound_volume, 0, 100) / 100.0);
	m_saved_sound->play();
}

void NotificationManager::play_error_sound(bool force)
{
	if (m_test_mode) {
		return;
	}
	const auto &cfg = Config::instance().data();
	if (!force && !cfg.sound_on_error) {
		return;
	}

	ensure_sounds();
	if (!m_error_sound || m_error_sound->source().isEmpty()) {
		return;
	}
	m_error_sound->setVolume(std::clamp(cfg.sound_volume, 0, 100) / 100.0);
	m_error_sound->play();
}

void NotificationManager::notify_replay_saved(const std::string &game_title, int duration_sec, const std::string &file_path)
{
	play_saved_sound();

	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_replay_saved) {
		return;
	}

	m_last_saved_clip_path = file_path;
	m_last_notification_type = "replay_saved";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr("PlayTape — Powtórka Zapisana");
		QString msg;
		if (!game_title.empty() && game_title != "Brak gry") {
			msg = tr("Zapisano powtórkę z gry %1 (%2s).\nKliknij, aby otworzyć edytor klipu.")
			      .arg(QString::fromStdString(game_title))
			      .arg(duration_sec);
		} else {
			msg = tr("Zapisano powtórkę (%1s).\nKliknij, aby otworzyć edytor klipu.")
			      .arg(duration_sec);
		}

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 5000);
		Logger::info("NotificationManager: Dispatched replay saved notification for: " + file_path);
	}
}

void NotificationManager::notify_smart_clip_saved(const std::string &description, const std::string &file_path)
{
	play_saved_sound();

	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.smart_clip_notifications) {
		return;
	}

	m_last_saved_clip_path = file_path;
	m_last_notification_type = "replay_saved";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr("PlayTape — Smart Clip");
		QString msg = QString("⚡ Automatycznie zapisano klip: %1\nKliknij, aby otworzyć edytor.")
		              .arg(QString::fromStdString(description));

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 6000);
		Logger::info("NotificationManager: Dispatched smart clip notification for: " + file_path);
	}
}

void NotificationManager::notify_replay_error(const std::string &error_msg)
{
	play_error_sound();

	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}

	auto now = std::chrono::steady_clock::now();
	if (std::chrono::duration_cast<std::chrono::seconds>(now - m_last_error_warn_time).count() < 10) {
		return; // Debounce
	}
	m_last_error_warn_time = now;
	m_last_notification_type = "replay_error";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr("PlayTape — Błąd Zapisu Powtórki");
		QString msg = QString::fromStdString(error_msg.empty() ? "Nie udało się zapisać powtórki. Sprawdź dostępne miejsce na dysku." : error_msg);

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Warning, 6000);
		Logger::warning("NotificationManager: Dispatched replay error notification.");
	}
}

void NotificationManager::notify_low_disk(uint64_t free_mb, const std::string &folder_path)
{
	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_low_disk) {
		return;
	}

	auto now = std::chrono::steady_clock::now();
	if (std::chrono::duration_cast<std::chrono::seconds>(now - m_last_disk_warn_time).count() < 600) {
		return; // Debounce to once per 10 minutes
	}
	m_last_disk_warn_time = now;
	m_last_notification_type = "low_disk";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr("PlayTape — Mało miejsca na dysku");
		QString msg = tr("Na dysku nagrań pozostało tylko %1 MB wolnego miejsca!\nZwolnij miejsce, aby uniknąć przerw w nagrywaniu.")
		              .arg(free_mb);

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Warning, 7000);
		Logger::warning("NotificationManager: Low disk space alert triggered (" + std::to_string(free_mb) + " MB free).");
	}
}

void NotificationManager::notify_capture_lost(const std::string &game_title)
{
	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}

	m_last_notification_type = "capture_lost";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr("PlayTape — Utrata przechwytywania");
		QString msg = tr("Utracono bezpośrednie przechwytywanie okna gry %1. Replay powróci do gotowości.")
		              .arg(QString::fromStdString(game_title));

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Warning, 5000);
	}
}

void NotificationManager::notify_capture_fallback(const std::string &game_title)
{
	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}

	m_last_notification_type = "capture_fallback";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		const auto text = [](const char *key) {
			const char *t = obs_module_text(key);
			return QString::fromUtf8(t ? t : key);
		};
		QString title = text("PlayTape.Notif.CaptureFallbackTitle");
		QString msg = text("PlayTape.Notif.CaptureFallbackBody").arg(QString::fromStdString(game_title));
		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 5000);
	}
}

void NotificationManager::check_disk_space(const std::string &recordings_path)
{
	std::wstring wpath;
	if (recordings_path.empty()) {
		std::filesystem::path p = std::filesystem::temp_directory_path();
		wpath = p.wstring();
	} else {
		wpath = std::wstring(recordings_path.begin(), recordings_path.end());
	}

	ULARGE_INTEGER free_bytes_available;
	ULARGE_INTEGER total_number_of_bytes;
	ULARGE_INTEGER total_number_of_free_bytes;

	if (GetDiskFreeSpaceExW(wpath.c_str(), &free_bytes_available, &total_number_of_bytes, &total_number_of_free_bytes)) {
		uint64_t free_mb = free_bytes_available.QuadPart / (1024 * 1024);
		uint32_t threshold_mb = Config::instance().data().low_disk_warning_mb;

		if (free_mb < threshold_mb) {
			notify_low_disk(free_mb, recordings_path);
		}
	}
}

void NotificationManager::on_tray_message_clicked()
{
	Logger::info("NotificationManager: Tray notification clicked. Type=" + m_last_notification_type);
	emit notification_clicked(QString::fromStdString(m_last_notification_type), QString::fromStdString(m_last_saved_clip_path));
}

} // namespace playtape::core
