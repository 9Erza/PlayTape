#include "core/clip_save_pipeline.hpp"

#include "core/clip_index_manager.hpp"
#include "core/config.hpp"
#include "core/game_discovery_service.hpp"
#include "core/logger.hpp"
#include "core/notification_manager.hpp"
#include "core/replay_controller.hpp"
#include "core/service_manager.hpp"
#include "core/smart_clip_scheduler.hpp"
#include "playtape/logic/bookmarks.hpp"
#include "playtape/logic/clip_naming.hpp"
#include "playtape/logic/library_cleanup.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>

namespace playtape::core {

std::string place_saved_clip(const std::string &clip_path, const std::string &game_name, bool rename,
			     bool move_to_game_folder)
{
	if (game_name.empty() || (!rename && !move_to_game_folder)) {
		return clip_path;
	}
	// The file is complete at REPLAY_BUFFER_SAVED; if it is still locked we keep OBS's name and folder.
	const QFileInfo src(QString::fromStdString(clip_path));
	const QDateTime when = src.lastModified();
	QDir target_dir = src.dir();
	if (move_to_game_folder) {
		const QString folder = QString::fromStdString(logic::game_folder_name(game_name));
		if (target_dir.mkpath(folder)) {
			target_dir.cd(folder);
		}
	}
	const QString base = rename ? QString::fromStdString(logic::clip_base_name(
					      game_name, when.date().year(), when.date().month(), when.date().day(),
					      when.time().hour(), when.time().minute(), when.time().second()))
				    : src.completeBaseName();
	QString target = target_dir.filePath(base + "." + src.suffix());
	for (int n = 2; QFileInfo::exists(target) && n < 100; ++n) {
		target = target_dir.filePath(QString("%1 (%2).%3").arg(base).arg(n).arg(src.suffix()));
	}
	if (!QFile::rename(src.absoluteFilePath(), target)) {
		Logger::warning("L-02: could not rename " + clip_path + ", keeping the OBS name.");
		return clip_path;
	}
	Logger::info("L-02: clip renamed to " + target.toStdString());
	return QDir::toNativeSeparators(target).toStdString();
}

std::optional<ClipSaveResult> process_saved_clip(const ClipSaveRequest &request, const ClipSaveHooks &hooks)
{
	if (request.clip_path.empty() || !QFileInfo::exists(QString::fromStdString(request.clip_path))) {
		Logger::warning("ClipSavePipeline: saved clip is not on disk: " + request.clip_path);
		return std::nullopt;
	}
	const GameIdentity &identity = request.identity;

	ClipSaveResult result;
	result.clip_path = place_saved_clip(request.clip_path, identity.game_name, request.name_after_game,
					    request.game_folders);
	result.moved = result.clip_path != request.clip_path;

	// L-08c: cache the game's exe icon for the clip library.
	if (hooks.remember_game_icon) {
		hooks.remember_game_icon(identity);
	}

	SmartClipScheduler::instance().on_replay_buffer_saved(result.clip_path);
	// PERF-03: registration returns at once; whatever needs the duration waits for the background probe.
	auto &index = ClipIndexManager::instance();
	const ClipMetadata registered = index.register_new_replay(result.clip_path, identity);
	result.clip_id = registered.id;
	result.is_smart_clip = registered.is_smart_clip;
	result.smart_event_description = registered.smart_event_description;

	// UX-13: the newest "mark the moment" inside this clip becomes its timeline marker.
	// UX-07a: the "short clip" hotkey keeps only the last N seconds of this save.
	const double mark_before_end = request.mark_seconds_before_end;
	const int keep = request.short_clip_seconds;
	index.when_probed(result.clip_path, [mark_before_end, keep, identity,
					     trim = hooks.trim_short_clip](const ClipMetadata &probed) {
		const double mark = logic::marker_offset_in_clip(mark_before_end, probed.duration_seconds);
		if (mark >= 0.0 && probed.highlight_marker_sec < 0.0) {
			ClipMetadata marked = probed;
			marked.highlight_marker_sec = mark;
			ClipIndexManager::instance().add_or_update_clip(marked);
		}
		if (keep > 0 && trim) {
			trim(probed, keep, identity, mark_before_end);
		}
	});

	const QFileInfo fi(QString::fromStdString(result.clip_path));
	result.file_name = fi.fileName().toStdString();
	result.game_label = request.has_active_game
				    ? (identity.game_name.empty() ? identity.exe_name : identity.game_name)
				    : std::string("Wideo"); // PT_NO_LOC: unchanged tray title before A-02b

	// UX-07b: keep the library under the optional size limit (oldest non-favorites -> Recycle Bin).
	// PERF-03: the Recycle Bin work runs off the UI thread.
	if (request.library_limit_gb > 0) {
		index.enforce_size_limit_async(logic::gigabytes_to_bytes(request.library_limit_gb), result.clip_id,
					       [done = hooks.library_cleaned](int moved) {
						       if (done && moved > 0) {
							       done(moved);
						       }
					       });
	}
	return result;
}

std::optional<ClipSaveRequest> read_clip_save_request()
{
	auto &replay = ServiceManager::instance().replay_controller();
	const auto clip = replay.last_saved_clip();
	if (clip.path.empty() || !QFileInfo::exists(QString::fromStdString(clip.path))) {
		Logger::warning("ClipSavePipeline: replay saved, but the clip file does not exist on disk yet: " +
				clip.path);
		return std::nullopt;
	}
	const auto session = ServiceManager::instance().discovery_service().current_session();
	const auto &cfg = Config::instance().data();

	ClipSaveRequest request;
	request.clip_path = clip.path;
	request.file_size_bytes = clip.file_size_bytes;
	request.identity = session.identity;
	request.has_active_game = session.has_active_game();
	request.name_after_game = cfg.name_clips_after_game;
	request.game_folders = cfg.clips_in_game_folders;
	request.library_limit_gb = cfg.library_limit_gb;
	request.mark_seconds_before_end = replay.mark_seconds_before_end_of_last_save(cfg.replay_buffer_seconds);
	request.short_clip_seconds = replay.take_pending_short_seconds();
	return request;
}

std::optional<ClipSaveResult> handle_replay_buffer_saved(const ClipSaveHooks &hooks)
{
	const auto request = read_clip_save_request();
	if (!request) {
		return std::nullopt;
	}
	auto result = process_saved_clip(*request, hooks);
	if (!result) {
		return std::nullopt;
	}
	if (result->moved) {
		ServiceManager::instance().replay_controller().update_last_saved_path(result->clip_path);
	}

	// M3-E: system tray notification & disk space check.
	auto &notifications = NotificationManager::instance();
	notifications.notify_replay_saved(result->game_label,
					  static_cast<int>(Config::instance().data().replay_buffer_seconds),
					  result->clip_path);
	notifications.check_disk_space(
		QFileInfo(QString::fromStdString(result->clip_path)).absolutePath().toStdString());
	return result;
}

} // namespace playtape::core
