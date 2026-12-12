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

namespace {

// Glyphs shown before the in-game toast text.
constexpr ushort kCheck = 0x2713;
constexpr ushort kFlag = 0x2691;
constexpr ushort kWarning = 0x26A0;

QString toast_line(ushort glyph, const QString &text)
{
	return QString(QChar(glyph)) + "  " + text;
}

// "Brak gry" is the replay controller's placeholder for "no game".
bool names_a_game(const std::string &title)
{
	return !title.empty() && title != "Brak gry"; // PT_NO_LOC
}

QString session_clips_text(int clips)
{
	switch (logic::polish_plural(clips)) {
	case logic::PluralForm::One:
		return tr_text("PlayTape.Session.ClipsOne", "%1 klip").arg(clips);
	case logic::PluralForm::Few:
		return tr_text("PlayTape.Session.ClipsFew", "%1 klipy").arg(clips);
	default:
		return tr_text("PlayTape.Session.ClipsMany", "%1 klipów").arg(clips);
	}
}

void load_sound(QObject *owner, QSoundEffect *&effect, const char *file)
{
	if (!effect) {
		effect = new QSoundEffect(owner);
	}
	if (!effect->source().isEmpty()) {
		return;
	}
	if (char *path = obs_module_file(file)) {
		effect->setSource(QUrl::fromLocalFile(QString::fromUtf8(path)));
		bfree(path);
	}
}

// What the replay buffer of the active profile will need on disk.
struct ReplayPlan {
	uint32_t seconds = 0;
	uint32_t cbr_kbps = 0; // 0 when the rate control has no fixed bitrate
	std::string encoder_id;
};

ReplayPlan read_replay_plan(config_t *profile)
{
	const auto text = [profile](const char *section, const char *key) {
		const char *value = config_get_string(profile, section, key);
		return std::string(value ? value : "");
	};
	const bool advanced = text("Output", "Mode") == "Advanced";
	const char *section = advanced ? "AdvOut" : "SimpleOutput";

	ReplayPlan plan;
	plan.seconds = static_cast<uint32_t>(config_get_uint(profile, section, "RecRBTime"));
	if (plan.seconds == 0) {
		plan.seconds = Config::instance().data().replay_buffer_seconds;
	}
	// Advanced mode keeps its rate control in the encoder settings: use the table estimate there.
	if (!advanced && text("SimpleOutput", "RecQuality") == "Stream") {
		plan.cbr_kbps = static_cast<uint32_t>(config_get_uint(profile, "SimpleOutput", "VBitrate"));
	}
	plan.encoder_id = text(section, "RecEncoder");
	return plan;
}

uint64_t required_replay_bytes(const ReplayPlan &plan)
{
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
		plan.cbr_kbps, width, height, fps, logic::codec_from_encoder_id(plan.encoder_id));
	return logic::estimate_required_disk_bytes(bitrate, plan.seconds);
}

std::string recording_folder()
{
	std::string folder;
	if (char *path = obs_frontend_get_current_record_output_path()) {
		folder = path;
		bfree(path);
	}
	return folder.empty() ? Config::instance().data().recordings_path : folder;
}

} // namespace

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

void NotificationManager::play_sound(QSoundEffect *&effect, bool enabled)
{
	if (m_test_mode || !enabled) {
		return;
	}
	// Both load on first use, so the other one is ready when it is needed.
	load_sound(this, m_saved_sound, "sounds/saved.wav");
	load_sound(this, m_error_sound, "sounds/error.wav");
	if (effect->source().isEmpty()) {
		return;
	}
	effect->setVolume(std::clamp(Config::instance().data().sound_volume, 0, 100) / 100.0);
	effect->play();
}

void NotificationManager::play_saved_sound(bool force)
{
	play_sound(m_saved_sound, force || Config::instance().data().sound_on_save);
}

void NotificationManager::play_error_sound(bool force)
{
	play_sound(m_error_sound, force || Config::instance().data().sound_on_error);
}

bool NotificationManager::tray_visible() const
{
	return m_tray_icon && m_tray_icon->isVisible();
}

void NotificationManager::set_click_action(const char *type, const std::string &target)
{
	m_last_notification_type = type;
	m_last_saved_clip_path = target;
}

void NotificationManager::show_balloon(const QString &title, const QString &message,
				       QSystemTrayIcon::MessageIcon icon, int milliseconds)
{
	if (tray_visible()) {
		m_tray_icon->showMessage(title, message, icon, milliseconds);
	}
}

void NotificationManager::request_toast(ushort glyph, const QString &text)
{
	if (m_test_mode || !Config::instance().data().ingame_toast_enabled) {
		return;
	}
	emit toast_requested(toast_line(glyph, text));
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
	request_toast(kFlag, tr_text("PlayTape.Toast.Marked", "Moment oznaczony — trafi do następnego klipu"));
}

void NotificationManager::request_saved_toast(const std::string &game_title, int duration_sec)
{
	const QChar dot(0x00B7);
	QString text = tr_text("PlayTape.Toast.Saved", "Klip zapisany");
	if (duration_sec > 0) {
		text += QString(" %1 %2 s").arg(dot).arg(duration_sec);
	}
	if (names_a_game(game_title)) {
		text += QString(" %1 ").arg(dot) + QString::fromStdString(game_title);
	}
	request_toast(kCheck, text);
}

void NotificationManager::notify_update_available(const std::string &version, const std::string &url)
{
	if (m_test_mode) {
		return;
	}
	set_click_action("update_available", url); // see PlayTapeWorkspace::on_notification_clicked
	show_balloon(tr_text("PlayTape.Update.NotifyTitle", "PlayTape — dostępna aktualizacja"),
		     tr_text("PlayTape.Update.NotifyBody", "Wersja %1 jest dostępna. Kliknij, aby otworzyć stronę wydania.")
			     .arg(QString::fromStdString(version)),
		     QSystemTrayIcon::Information, 8000);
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
	if (!tray_visible()) {
		return;
	}
	const QString title = tr_text("PlayTape.Session.Title", "PlayTape — koniec sesji: %1")
				      .arg(QString::fromStdString(game));
	const QString message = QString("%1 · %2 (%3)")
					.arg(QString::fromStdString(logic::format_session_length(duration_sec)),
					     session_clips_text(clips),
					     QString::fromStdString(logic::format_size_short(bytes)));
	show_balloon(title, message, QSystemTrayIcon::Information, 6000);
	Logger::info("NotificationManager: session summary for " + game + ": " + std::to_string(clips) + " clips.");
}

void NotificationManager::notify_replay_saved(const std::string &game_title, int duration_sec, const std::string &file_path)
{
	play_saved_sound();
	count_session_clip(file_path);
	request_saved_toast(game_title, duration_sec);

	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_replay_saved) {
		return;
	}
	set_click_action("replay_saved", file_path);
	if (!tray_visible()) {
		return;
	}
	const QString message =
		names_a_game(game_title)
			? tr_text("PlayTape.Notif.SavedGame",
				  "Zapisano powtórkę z gry %1 (%2s).\nKliknij, aby otworzyć edytor klipu.")
				  .arg(QString::fromStdString(game_title))
				  .arg(duration_sec)
			: tr_text("PlayTape.Notif.Saved", "Zapisano powtórkę (%1s).\nKliknij, aby otworzyć edytor klipu.")
				  .arg(duration_sec);
	show_balloon(tr_text("PlayTape.Notif.SavedTitle", "PlayTape — Powtórka Zapisana"), message,
		     QSystemTrayIcon::Information, 5000);
	Logger::info("NotificationManager: Dispatched replay saved notification for: " + file_path);
}

void NotificationManager::notify_smart_clip_saved(const std::string &description, const std::string &file_path)
{
	play_saved_sound();
	count_session_clip(file_path);

	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.smart_clip_notifications) {
		return;
	}
	set_click_action("replay_saved", file_path);
	if (!tray_visible()) {
		return;
	}
	show_balloon(tr_text("PlayTape.Notif.SmartTitle", "PlayTape — Smart Clip"),
		     tr_text("PlayTape.Notif.SmartSavedBody",
			     "⚡ Automatycznie zapisano klip: %1\nKliknij, aby otworzyć edytor.")
			     .arg(QString::fromStdString(description)),
		     QSystemTrayIcon::Information, 6000);
	Logger::info("NotificationManager: Dispatched smart clip notification for: " + file_path);
}

void NotificationManager::notify_replay_error(const std::string &error_msg)
{
	++m_replay_errors;
	play_error_sound();
	// N-01: the player is usually in a full-screen game; the in-game toast is the visible signal.
	request_toast(kWarning, tr_text("PlayTape.Toast.SaveFailed", "Nie udało się zapisać klipu"));

	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}
	const auto now = std::chrono::steady_clock::now();
	if (now - m_last_error_warn_time < std::chrono::seconds(10)) {
		return; // Debounce
	}
	m_last_error_warn_time = now;
	m_last_notification_type = "replay_error";
	if (!tray_visible()) {
		return;
	}
	const QString message =
		error_msg.empty() ? tr_text("PlayTape.Notif.SaveFailedBody",
					    "Nie udało się zapisać powtórki. Sprawdź dostępne miejsce na dysku.")
				  : QString::fromStdString(error_msg);
	show_balloon(tr_text("PlayTape.Notif.ErrorTitle", "PlayTape — Błąd Zapisu Powtórki"), message,
		     QSystemTrayIcon::Warning, 6000);
	Logger::warning("NotificationManager: Dispatched replay error notification.");
}

void NotificationManager::notify_output_error(const QString &message)
{
	const auto &config = Config::instance().data();
	if (!config.notifications_enabled || !config.notify_on_errors) {
		return;
	}
	const bool deliverable = m_test_mode || tray_visible();
	if (!deliverable) {
		return;
	}
	set_click_action("output_error", {});
	if (!m_test_mode) {
		show_balloon(QStringLiteral("PlayTape"), message, QSystemTrayIcon::Warning, 6000);
	}
}

void NotificationManager::notify_low_disk(uint64_t free_mb, const std::string &folder_path)
{
	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_low_disk) {
		return;
	}
	const auto now = std::chrono::steady_clock::now();
	if (now - m_last_disk_warn_time < std::chrono::minutes(10)) {
		return; // Debounce
	}
	m_last_disk_warn_time = now;
	set_click_action("low_disk", folder_path); // L-13: click opens the recordings folder
	if (!tray_visible()) {
		return;
	}
	show_balloon(tr_text("PlayTape.Notif.LowDiskTitle", "PlayTape — Mało miejsca na dysku"),
		     tr_text("PlayTape.Notif.LowDiskText",
			     "Na dysku nagrań pozostało tylko %1 MB wolnego miejsca!\nZwolnij miejsce, aby uniknąć przerw w nagrywaniu.")
			     .arg(free_mb),
		     QSystemTrayIcon::Warning, 7000);
	Logger::warning("NotificationManager: Low disk space alert triggered (" + std::to_string(free_mb) +
			" MB free).");
}

void NotificationManager::notify_capture_lost(const std::string &game_title)
{
	++m_capture_lost;
	play_error_sound();
	request_toast(kWarning, tr_text("PlayTape.Toast.CaptureLost", "Utracono obraz gry — powtórka może być czarna"));

	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}
	m_last_notification_type = "capture_lost";
	if (!tray_visible()) {
		return;
	}
	show_balloon(tr_text("PlayTape.Notif.CaptureLostTitle", "PlayTape — Utrata przechwytywania"),
		     tr_text("PlayTape.Notif.CaptureLostText",
			     "Utracono bezpośrednie przechwytywanie okna gry %1. Replay powróci do gotowości.")
			     .arg(QString::fromStdString(game_title)),
		     QSystemTrayIcon::Warning, 5000);
}

void NotificationManager::notify_capture_fallback(const std::string &game_title)
{
	const auto &cfg = Config::instance().data();
	if (!cfg.notifications_enabled || !cfg.notify_on_errors) {
		return;
	}
	m_last_notification_type = "capture_fallback";
	if (!tray_visible()) {
		return;
	}
	show_balloon(tr_text("PlayTape.Notif.CaptureFallbackTitle"),
		     tr_text("PlayTape.Notif.CaptureFallbackBody").arg(QString::fromStdString(game_title)),
		     QSystemTrayIcon::Information, 5000);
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
	config_t *profile = obs_frontend_get_profile_config();
	if (!profile) {
		return;
	}
	const ReplayPlan plan = read_replay_plan(profile);
	const std::string folder = recording_folder();
	if (folder.empty()) {
		return;
	}
	std::error_code ec;
	const auto space = std::filesystem::space(closest_existing(to_path(folder)), ec);
	if (ec) {
		return; // unknown free space (e.g. drive not connected): do not guess
	}
	warn_session_disk_space(pid, creation_time, {space.available, required_replay_bytes(plan)}, folder);
}

bool NotificationManager::warn_session_disk_space(uint32_t pid, uint64_t creation_time, const DiskBudget &disk,
						  const std::string &folder_path)
{
	if (!m_disk_checked_sessions.insert({pid, creation_time}).second) {
		return false;
	}
	if (!Config::instance().data().notify_on_low_disk || disk.free_bytes >= disk.required_bytes) {
		return false;
	}
	const std::string free_text = logic::format_size_short(disk.free_bytes);
	const std::string needed_text = logic::format_size_short(disk.required_bytes);
	Logger::warning("NotificationManager: not enough disk space for replays (" + free_text + " free, " +
			needed_text + " needed).");
	if (!m_test_mode) {
		announce_low_session_disk(tr_text("PlayTape.Toast.LowDiskSession",
						  "Mało miejsca na powtórki: wolne %1, potrzeba ok. %2")
						  .arg(QString::fromStdString(free_text),
						       QString::fromStdString(needed_text)),
					  folder_path);
	}
	return true;
}

// One popup only: the in-game toast, or the tray balloon when the toast is turned off.
void NotificationManager::announce_low_session_disk(const QString &message, const std::string &folder_path)
{
	const auto &cfg = Config::instance().data();
	if (cfg.ingame_toast_enabled) {
		request_toast(kWarning, message);
		return;
	}
	if (!cfg.notifications_enabled || !tray_visible()) {
		return;
	}
	set_click_action("low_disk", folder_path); // click opens the recordings folder
	show_balloon(tr_text("PlayTape.Notif.LowDiskTitle", "PlayTape — Mało miejsca na dysku"), message,
		     QSystemTrayIcon::Warning, 7000);
}

void NotificationManager::on_tray_message_clicked()
{
	Logger::info("NotificationManager: Tray notification clicked. Type=" + m_last_notification_type);
	emit notification_clicked(QString::fromStdString(m_last_notification_type), QString::fromStdString(m_last_saved_clip_path));
}

} // namespace playtape::core
