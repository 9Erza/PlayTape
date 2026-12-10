#include "notification_manager.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "path_utils.hpp"
#include "../frontend/tr_text.hpp"
#include <obs-module.h>
#include <obs.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>
#include <util/bmem.h>
#include <QSoundEffect>
#include <QUrl>
#include "playtape/logic/disk_space.hpp"
#include "playtape/logic/session_summary.hpp"
#include <QFileInfo>
#include <windows.h>
#include <algorithm>
#include <filesystem>

namespace playtape::core {

using playtape::frontend::tr_text; // I-01g: localized notifications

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

void NotificationManager::count_session_clip(const std::string &file_path)
{
	if (m_session_game.empty()) {
		return;
	}
	++m_session_clips;
	const QFileInfo fi(QString::fromStdString(file_path));
	if (fi.exists()) {
		m_session_bytes += static_cast<uint64_t>(fi.size());
	}
}

void NotificationManager::request_marked_toast()
{
	if (m_test_mode || !Config::instance().data().ingame_toast_enabled) {
		return;
	}
	emit toast_requested(QString(QChar(0x2691)) + "  " +
			     tr_text("PlayTape.Toast.Marked", "Moment oznaczony — trafi do następnego klipu"));
}

void NotificationManager::request_saved_toast(const std::string &game_title, int duration_sec)
{
	if (m_test_mode || !Config::instance().data().ingame_toast_enabled) {
		return;
	}
	const char *saved = obs_module_text("PlayTape.Toast.Saved");
	const QChar check(0x2713);
	const QChar dot(0x00B7);
	QString text = QString(check) + "  " +
		       QString::fromUtf8((saved && std::string(saved) != "PlayTape.Toast.Saved") ? saved : "Klip zapisany");
	if (duration_sec > 0) {
		text += QString(" %1 %2 s").arg(dot).arg(duration_sec);
	}
	if (!game_title.empty() && game_title != "Brak gry") {
		text += QString(" %1 ").arg(dot) + QString::fromStdString(game_title);
	}
	emit toast_requested(text);
}

void NotificationManager::notify_update_available(const std::string &version, const std::string &url)
{
	if (m_test_mode) {
		return;
	}
	m_last_notification_type = "update_available";
	m_last_saved_clip_path = url; // click target (see PlayTapeWorkspace::on_notification_clicked)
	if (m_tray_icon && m_tray_icon->isVisible()) {
		m_tray_icon->showMessage(
			tr_text("PlayTape.Update.NotifyTitle", "PlayTape — dostępna aktualizacja"),
			tr_text("PlayTape.Update.NotifyBody", "Wersja %1 jest dostępna. Kliknij, aby otworzyć stronę wydania.")
				.arg(QString::fromStdString(version)),
			QSystemTrayIcon::Information, 8000);
	}
}

void NotificationManager::session_started(const std::string &game_name)
{
	if (game_name == m_session_game) {
		return; // same game (foreground/background switch), keep counting
	}
	m_session_game = game_name;
	m_session_clips = 0;
	m_session_bytes = 0;
}

void NotificationManager::session_ended(const std::string &game_name, int64_t duration_sec)
{
	const int clips = m_session_clips;
	const uint64_t bytes = m_session_bytes;
	const std::string game = game_name.empty() ? m_session_game : game_name;
	m_session_game.clear();
	m_session_clips = 0;
	m_session_bytes = 0;

	if (clips <= 0 || m_test_mode) {
		return; // nothing worth a notification
	}
	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_replay_saved) {
		return;
	}
	m_last_notification_type = "session_summary";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		const char *key = "PlayTape.Session.ClipsMany";
		const char *fallback = "%1 klipów";
		switch (logic::polish_plural(clips)) {
		case logic::PluralForm::One:
			key = "PlayTape.Session.ClipsOne";
			fallback = "%1 klip";
			break;
		case logic::PluralForm::Few:
			key = "PlayTape.Session.ClipsFew";
			fallback = "%1 klipy";
			break;
		default:
			break;
		}
		const char *clips_text = obs_module_text(key);
		QString clips_str = QString::fromUtf8((clips_text && std::string(clips_text) != key) ? clips_text : fallback)
					    .arg(clips);
		const char *title_text = obs_module_text("PlayTape.Session.Title");
		QString title = QString::fromUtf8((title_text && std::string(title_text) != "PlayTape.Session.Title")
							  ? title_text
							  : "PlayTape — koniec sesji: %1")
					.arg(QString::fromStdString(game));
		QString msg = QString("%1 · %2 (%3)")
				      .arg(QString::fromStdString(logic::format_session_length(duration_sec)), clips_str,
					   QString::fromStdString(logic::format_size_short(bytes)));
		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 6000);
		Logger::info("NotificationManager: session summary for " + game + ": " + std::to_string(clips) + " clips.");
	}
}

void NotificationManager::notify_replay_saved(const std::string &game_title, int duration_sec, const std::string &file_path)
{
	play_saved_sound();
	count_session_clip(file_path);
	request_saved_toast(game_title, duration_sec);

	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_replay_saved) {
		return;
	}

	m_last_saved_clip_path = file_path;
	m_last_notification_type = "replay_saved";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr_text("PlayTape.Notif.SavedTitle", "PlayTape — Powtórka Zapisana");
		QString msg;
		if (!game_title.empty() && game_title != "Brak gry") {
			msg = tr_text("PlayTape.Notif.SavedGame", "Zapisano powtórkę z gry %1 (%2s).\nKliknij, aby otworzyć edytor klipu.")
			      .arg(QString::fromStdString(game_title))
			      .arg(duration_sec);
		} else {
			msg = tr_text("PlayTape.Notif.Saved", "Zapisano powtórkę (%1s).\nKliknij, aby otworzyć edytor klipu.")
			      .arg(duration_sec);
		}

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 5000);
		Logger::info("NotificationManager: Dispatched replay saved notification for: " + file_path);
	}
}

void NotificationManager::notify_smart_clip_saved(const std::string &description, const std::string &file_path)
{
	play_saved_sound();
	count_session_clip(file_path);

	auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.smart_clip_notifications) {
		return;
	}

	m_last_saved_clip_path = file_path;
	m_last_notification_type = "replay_saved";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr_text("PlayTape.Notif.SmartTitle", "PlayTape — Smart Clip");
		QString msg = tr_text("PlayTape.Notif.SmartSavedBody", "⚡ Automatycznie zapisano klip: %1\nKliknij, aby otworzyć edytor.")
		              .arg(QString::fromStdString(description));

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Information, 6000);
		Logger::info("NotificationManager: Dispatched smart clip notification for: " + file_path);
	}
}

void NotificationManager::notify_replay_error(const std::string &error_msg)
{
	++m_replay_errors;
	play_error_sound();

	auto &cfg = Config::instance().data();
	// N-01: the player is usually in a full-screen game; the in-game toast is the visible signal.
	if (!m_test_mode && cfg.ingame_toast_enabled) {
		emit toast_requested(QString(QChar(0x26A0)) + "  " +
				     tr_text("PlayTape.Toast.SaveFailed", "Nie udało się zapisać klipu"));
	}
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
		QString title = tr_text("PlayTape.Notif.ErrorTitle", "PlayTape — Błąd Zapisu Powtórki");
		QString msg = error_msg.empty() ? tr_text("PlayTape.Notif.SaveFailedBody", "Nie udało się zapisać powtórki. Sprawdź dostępne miejsce na dysku.")
		                                : QString::fromStdString(error_msg);

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Warning, 6000);
		Logger::warning("NotificationManager: Dispatched replay error notification.");
	}
}

void NotificationManager::notify_output_error(const QString &message)
{
	const auto &config = Config::instance().data();
	if (!config.notifications_enabled || !config.notify_on_errors ||
	    (!m_test_mode && (!m_tray_icon || !m_tray_icon->isVisible()))) {
		return;
	}

	m_last_notification_type = "output_error";
	m_last_saved_clip_path.clear();
	if (!m_test_mode) {
		m_tray_icon->showMessage(QStringLiteral("PlayTape"), message, QSystemTrayIcon::Warning, 6000);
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
	m_last_saved_clip_path = folder_path; // L-13: click opens the recordings folder

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr_text("PlayTape.Notif.LowDiskTitle", "PlayTape — Mało miejsca na dysku");
		QString msg = tr_text("PlayTape.Notif.LowDiskText", "Na dysku nagrań pozostało tylko %1 MB wolnego miejsca!\nZwolnij miejsce, aby uniknąć przerw w nagrywaniu.")
		              .arg(free_mb);

		m_tray_icon->showMessage(title, msg, QSystemTrayIcon::Warning, 7000);
		Logger::warning("NotificationManager: Low disk space alert triggered (" + std::to_string(free_mb) + " MB free).");
	}
}

void NotificationManager::notify_capture_lost(const std::string &game_title)
{
	++m_capture_lost;
	play_error_sound();
	auto &cfg = Config::instance().data();
	if (!m_test_mode && cfg.ingame_toast_enabled) {
		emit toast_requested(QString(QChar(0x26A0)) + "  " +
				     tr_text("PlayTape.Toast.CaptureLost", "Utracono obraz gry — powtórka może być czarna"));
	}
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}

	m_last_notification_type = "capture_lost";

	if (m_tray_icon && m_tray_icon->isVisible()) {
		QString title = tr_text("PlayTape.Notif.CaptureLostTitle", "PlayTape — Utrata przechwytywania");
		QString msg = tr_text("PlayTape.Notif.CaptureLostText", "Utracono bezpośrednie przechwytywanie okna gry %1. Replay powróci do gotowości.")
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

std::optional<uint64_t> NotificationManager::free_disk_bytes(const std::string &utf8_path)
{
	// L-13: the path is UTF-8; to_path keeps "ąćęłńóśźż" intact (a byte-by-byte wstring did not).
	const std::filesystem::path path =
		utf8_path.empty() ? std::filesystem::temp_directory_path() : to_path(utf8_path);
	ULARGE_INTEGER free_bytes_available;
	if (!GetDiskFreeSpaceExW(path.wstring().c_str(), &free_bytes_available, nullptr, nullptr)) {
		Logger::warning("NotificationManager: could not read free disk space for " + utf8_path);
		return std::nullopt;
	}
	return static_cast<uint64_t>(free_bytes_available.QuadPart);
}

void NotificationManager::check_disk_space(const std::string &recordings_path)
{
	const auto free_bytes = free_disk_bytes(recordings_path);
	if (!free_bytes) {
		return;
	}
	const uint64_t free_mb = *free_bytes / (1024 * 1024);
	if (free_mb < Config::instance().data().low_disk_warning_mb) {
		notify_low_disk(free_mb, recordings_path);
	}
}

void NotificationManager::check_session_disk_space(uint32_t pid, uint64_t creation_time)
{
	if (m_test_mode || m_disk_checked_sessions.count({pid, creation_time}) > 0) {
		return;
	}

	const auto &cfg = Config::instance().data();
	config_t *profile = obs_frontend_get_profile_config();
	if (!profile) {
		return;
	}

	const auto text = [profile](const char *section, const char *key) {
		const char *value = config_get_string(profile, section, key);
		return std::string(value ? value : "");
	};
	const bool advanced = text("Output", "Mode") == "Advanced";
	const char *section = advanced ? "AdvOut" : "SimpleOutput";

	uint32_t seconds = static_cast<uint32_t>(config_get_uint(profile, section, "RecRBTime"));
	if (seconds == 0) {
		seconds = cfg.replay_buffer_seconds;
	}
	// Advanced mode keeps its rate control in the encoder settings: use the table estimate there.
	const uint32_t cbr_kbps = !advanced && text("SimpleOutput", "RecQuality") == "Stream"
					  ? static_cast<uint32_t>(config_get_uint(profile, "SimpleOutput", "VBitrate"))
					  : 0;

	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t fps = 0;
	obs_video_info video;
	if (obs_get_video_info(&video) && video.fps_den > 0) {
		width = video.output_width;
		height = video.output_height;
		fps = video.fps_num / video.fps_den;
	}

	const uint32_t bitrate = logic::estimate_replay_bitrate_kbps(
		cbr_kbps, width, height, fps, logic::codec_from_encoder_id(text(section, "RecEncoder")));

	std::string folder;
	if (char *path = obs_frontend_get_current_record_output_path()) {
		folder = path;
		bfree(path);
	}
	if (folder.empty()) {
		folder = cfg.recordings_path;
	}
	if (folder.empty()) {
		return;
	}

	// The folder may not exist before the first save: measure its closest existing parent.
	std::error_code ec;
	std::filesystem::path existing = to_path(folder);
	while (existing.has_relative_path() && !std::filesystem::exists(existing, ec)) {
		existing = existing.parent_path();
	}
	const auto space = std::filesystem::space(existing, ec);
	if (ec) {
		return; // unknown free space (e.g. drive not connected): do not guess
	}

	warn_session_disk_space(pid, creation_time, space.available,
				logic::estimate_required_disk_bytes(bitrate, seconds), folder);
}

bool NotificationManager::warn_session_disk_space(uint32_t pid, uint64_t creation_time, uint64_t free_bytes,
						  uint64_t required_bytes, const std::string &folder_path)
{
	if (!m_disk_checked_sessions.insert({pid, creation_time}).second) {
		return false;
	}
	const auto &cfg = Config::instance().data();
	if (!cfg.notify_on_low_disk || free_bytes >= required_bytes) {
		return false;
	}

	Logger::warning("NotificationManager: not enough disk space for replays (" +
			logic::format_size_short(free_bytes) + " free, " + logic::format_size_short(required_bytes) +
			" needed).");
	if (m_test_mode) {
		return true;
	}

	const QString message =
		tr_text("PlayTape.Toast.LowDiskSession", "Mało miejsca na powtórki: wolne %1, potrzeba ok. %2")
			.arg(QString::fromStdString(logic::format_size_short(free_bytes)),
			     QString::fromStdString(logic::format_size_short(required_bytes)));

	// One popup only: the in-game toast, or the tray balloon when the toast is turned off.
	if (cfg.ingame_toast_enabled) {
		emit toast_requested(QString(QChar(0x26A0)) + "  " + message);
	} else if (cfg.notifications_enabled && m_tray_icon && m_tray_icon->isVisible()) {
		m_last_notification_type = "low_disk";
		m_last_saved_clip_path = folder_path; // click opens the recordings folder
		m_tray_icon->showMessage(tr_text("PlayTape.Notif.LowDiskTitle", "PlayTape — Mało miejsca na dysku"),
					 message, QSystemTrayIcon::Warning, 7000);
	}
	return true;
}

void NotificationManager::on_tray_message_clicked()
{
	Logger::info("NotificationManager: Tray notification clicked. Type=" + m_last_notification_type);
	emit notification_clicked(QString::fromStdString(m_last_notification_type), QString::fromStdString(m_last_saved_clip_path));
}

} // namespace playtape::core
