#include "clip_index_manager.hpp"
#include "path_utils.hpp"
#include "clip_export_service.hpp"
#include "logger.hpp"
#include "main_thread.hpp"
#include "config.hpp"
#include "playtape/logic/clip_naming.hpp"

#include <obs-module.h>
#include <util/platform.h>
#include <util/bmem.h>

#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QSaveFile>
#include <QTimer>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#pragma comment(lib, "Shell32.lib")
#endif

#include <algorithm>
#include <chrono>

namespace playtape::core {

namespace {

std::string to_lower_str(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), ::tolower);
	return s;
}

} // namespace

ClipIndexManager &ClipIndexManager::instance()
{
	static ClipIndexManager s_instance;
	return s_instance;
}

ClipIndexManager::ClipIndexManager() = default;
ClipIndexManager::~ClipIndexManager()
{
	shutdown();
}

bool ClipIndexManager::initialize(const std::string &custom_storage_dir)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_) return true;

	if (!custom_storage_dir.empty()) {
		storage_dir_ = custom_storage_dir;
		index_file_path_ = to_utf8((to_path(storage_dir_) / "clips_index.json"));
	} else if (!obs_current_module()) {
		storage_dir_ = to_utf8(std::filesystem::temp_directory_path());
		index_file_path_ = to_utf8((to_path(storage_dir_) / "playtape_test_clips_index.json"));
	} else {
		char *p = obs_module_config_path("clips_index.json");
		if (p) {
			index_file_path_ = p;
			bfree(p);
			storage_dir_ = to_utf8(to_path(index_file_path_).parent_path());
		} else {
			storage_dir_ = to_utf8(std::filesystem::temp_directory_path());
			index_file_path_ = to_utf8((to_path(storage_dir_) / "clips_index.json"));
		}
	}

	os_mkdirs(storage_dir_.c_str());
	os_mkdirs(get_thumbnail_cache_dir().c_str());

	initialized_ = true;
	Logger::info("ClipIndexManager initialized. Index file: " + index_file_path_);

	load_index();
	return true;
}

void ClipIndexManager::shutdown()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!initialized_) return;
	}
	if (cleanup_thread_.joinable()) {
		cleanup_thread_.join(); // PERF-03
	}
	save_index(); // takes the lock itself (L-02b)
	std::lock_guard<std::mutex> lock(mutex_);
	probe_queue_.clear();
	probe_callbacks_.clear();
	clips_by_id_.clear();
	id_by_path_.clear();
	initialized_ = false;
	Logger::info("ClipIndexManager shut down.");
}

std::string ClipIndexManager::get_thumbnail_cache_dir() const
{
	if (!storage_dir_.empty()) {
		return to_utf8((to_path(storage_dir_) / "thumbnails"));
	}
	return to_utf8((std::filesystem::temp_directory_path() / "playtape_thumbnails"));
}

std::string ClipIndexManager::generate_clip_id(const std::string &file_path, int64_t timestamp) const
{
	std::string seed = file_path + "_" + std::to_string(timestamp);
	QByteArray hash = QCryptographicHash::hash(QByteArray::fromRawData(seed.data(), static_cast<int>(seed.size())), QCryptographicHash::Sha256);
	return hash.left(16).toHex().toStdString();
}

std::vector<ClipMetadata> ClipIndexManager::get_all_clips() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<ClipMetadata> result;
	result.reserve(clips_by_id_.size());
	for (const auto &[id, clip] : clips_by_id_) {
		if (!clip.is_missing) result.push_back(clip);
	}
	// Default sort newest first
	std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
		return a.created_at > b.created_at;
	});
	return result;
}

std::vector<ClipMetadata> ClipIndexManager::get_filtered_clips(const ClipFilterOptions &options) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<ClipMetadata> result;

	int64_t now_sec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	std::string query_lower = to_lower_str(options.search_query);
	std::string game_lower = to_lower_str(options.game_filter.empty() ? options.game_name : options.game_filter);

	for (const auto &[id, clip] : clips_by_id_) {
		if (clip.is_missing) continue;
		// Favorites filter
		if (options.favorites_only && !clip.is_favorite) {
			continue;
		}

		// Source filter (M4-B)
		if (options.source_filter == ClipSourceFilter::ManualOnly && clip.is_smart_clip) {
			continue;
		}
		if (options.source_filter == ClipSourceFilter::SmartOnly && !clip.is_smart_clip) {
			continue;
		}

		// Game filter
		if (game_lower == kOtherGamesFilter) {
			if (!clip.game_name.empty()) {
				continue;
			}
		} else if (!game_lower.empty() && game_lower != "all" && game_lower != "wszystkie gry") {
			if (to_lower_str(clip.game_name) != game_lower) {
				continue;
			}
		}

		// Search query filter
		if (!query_lower.empty()) {
			std::string t_low = to_lower_str(clip.display_title.empty() ? clip.file_name : clip.display_title);
			std::string f_low = to_lower_str(clip.file_name);
			std::string g_low = to_lower_str(clip.game_name);
			if (t_low.find(query_lower) == std::string::npos &&
			    f_low.find(query_lower) == std::string::npos &&
			    g_low.find(query_lower) == std::string::npos) {
				continue;
			}
		}

		// Date filter
		if (options.date_filter != ClipDateFilter::All && clip.created_at > 0) {
			int64_t age_sec = now_sec - clip.created_at;
			if (options.date_filter == ClipDateFilter::Today) {
				if (age_sec > 86400 || age_sec < 0) continue;
			} else if (options.date_filter == ClipDateFilter::Yesterday) {
				if (age_sec <= 86400 || age_sec > 172800) continue;
			} else if (options.date_filter == ClipDateFilter::Last7Days) {
				if (age_sec > 7 * 86400 || age_sec < 0) continue;
			} else if (options.date_filter == ClipDateFilter::Last30Days) {
				if (age_sec > 30 * 86400 || age_sec < 0) continue;
			}
		}

		result.push_back(clip);
	}

	sort_clips(result, options.sort_mode);
	return result;
}

void ClipIndexManager::sort_clips(std::vector<ClipMetadata> &result, ClipSortMode mode)
{
	switch (mode) {
	case ClipSortMode::NewestFirst:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.created_at > b.created_at;
		});
		break;
	case ClipSortMode::OldestFirst:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.created_at < b.created_at;
		});
		break;
	case ClipSortMode::DurationDesc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.duration_seconds > b.duration_seconds;
		});
		break;
	case ClipSortMode::DurationAsc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.duration_seconds < b.duration_seconds;
		});
		break;
	case ClipSortMode::SizeDesc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.file_size_bytes > b.file_size_bytes;
		});
		break;
	case ClipSortMode::SizeAsc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			return a.file_size_bytes < b.file_size_bytes;
		});
		break;
	case ClipSortMode::NameAsc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			std::string na = a.display_title.empty() ? a.file_name : a.display_title;
			std::string nb = b.display_title.empty() ? b.file_name : b.display_title;
			return to_lower_str(na) < to_lower_str(nb);
		});
		break;
	case ClipSortMode::NameDesc:
		std::sort(result.begin(), result.end(), [](const ClipMetadata &a, const ClipMetadata &b) {
			std::string na = a.display_title.empty() ? a.file_name : a.display_title;
			std::string nb = b.display_title.empty() ? b.file_name : b.display_title;
			return to_lower_str(na) > to_lower_str(nb);
		});
		break;
	}
}

void ClipIndexManager::verify_clip_files()
{
	std::lock_guard<std::mutex> lock(mutex_);
	for (auto &[id, clip] : clips_by_id_) {
		clip.is_missing = !QFileInfo::exists(QString::fromStdString(clip.file_path));
	}
}

std::optional<ClipMetadata> ClipIndexManager::get_clip_by_id(const std::string &id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = clips_by_id_.find(id);
	if (it != clips_by_id_.end()) {
		return it->second;
	}
	return std::nullopt;
}

std::optional<ClipMetadata> ClipIndexManager::get_clip_by_path(const std::string &path) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = id_by_path_.find(path);
	if (it != id_by_path_.end()) {
		auto cit = clips_by_id_.find(it->second);
		if (cit != clips_by_id_.end()) {
			return cit->second;
		}
	}
	return std::nullopt;
}

std::vector<std::string> ClipIndexManager::get_distinct_games() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<std::string> games;
	std::unordered_map<std::string, bool> seen;
	for (const auto &[id, clip] : clips_by_id_) {
		if (!clip.is_missing && !clip.game_name.empty() && !seen[clip.game_name]) {
			seen[clip.game_name] = true;
			games.push_back(clip.game_name);
		}
	}
	std::sort(games.begin(), games.end());
	return games;
}

bool ClipIndexManager::has_clips_without_game() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return std::any_of(clips_by_id_.begin(), clips_by_id_.end(), [](const auto &kv) {
		return !kv.second.is_missing && kv.second.game_name.empty();
	});
}

size_t ClipIndexManager::total_clip_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return std::count_if(clips_by_id_.begin(), clips_by_id_.end(), [](const auto &kv) {
		return !kv.second.is_missing;
	});
}

uint64_t ClipIndexManager::total_library_size_bytes() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	uint64_t total = 0;
	for (const auto &[id, clip] : clips_by_id_) {
		if (!clip.is_missing) total += clip.file_size_bytes;
	}
	return total;
}

bool ClipIndexManager::add_or_update_clip(const ClipMetadata &clip)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		clips_by_id_[clip.id] = clip;
		id_by_path_[clip.file_path] = clip.id;
	}
	save_index();
	notify_changed();
	return true;
}

bool ClipIndexManager::set_favorite(const std::string &id, bool favorite)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(id);
		if (it == clips_by_id_.end()) return false;
		it->second.is_favorite = favorite;
	}
	save_index();
	notify_changed();
	return true;
}

bool ClipIndexManager::set_display_title(const std::string &id, const std::string &title)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(id);
		if (it == clips_by_id_.end()) return false;
		it->second.display_title = title;
	}
	save_index();
	notify_changed();
	return true;
}

int ClipIndexManager::set_favorites(const std::vector<std::string> &ids, bool favorite)
{
	int changed = 0;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &id : ids) {
			auto it = clips_by_id_.find(id);
			if (it != clips_by_id_.end() && it->second.is_favorite != favorite) {
				it->second.is_favorite = favorite;
				++changed;
			}
		}
	}
	if (changed > 0) {
		save_index();
		notify_changed();
	}
	return changed;
}

bool ClipIndexManager::delete_clip(const std::string &id, bool move_to_trash)
{
	std::string path;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(id);
		if (it == clips_by_id_.end()) return false;
		path = it->second.file_path;
	}

	if (!path.empty()) {
		if (move_to_trash) {
			if (!move_to_recycle_bin(path)) {
				Logger::error("Failed to move clip to Recycle Bin: " + path);
				return false;
			}
		} else {
			QFile::remove(QString::fromStdString(path));
		}
	}

	return remove_from_index(id);
}

int ClipIndexManager::delete_clips(const std::vector<std::string> &ids, std::vector<std::string> *failed_ids)
{
	struct PendingClip {
		std::string id;
		std::string path;
	};
	std::vector<PendingClip> pending;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &id : ids) {
			auto it = clips_by_id_.find(id);
			if (it == clips_by_id_.end()) {
				if (failed_ids) failed_ids->push_back(id);
				continue;
			}
			pending.push_back({id, it->second.file_path});
		}
	}

	std::vector<std::string> moved;
	for (const auto &clip : pending) {
		if (!clip.path.empty() && !move_to_recycle_bin(clip.path)) {
			if (failed_ids) failed_ids->push_back(clip.id);
			continue;
		}
		moved.push_back(clip.id);
	}
	if (moved.empty()) {
		return 0;
	}

	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &id : moved) {
			auto it = clips_by_id_.find(id);
			if (it == clips_by_id_.end()) continue;
			id_by_path_.erase(it->second.file_path);
			probe_queue_.erase(std::remove(probe_queue_.begin(), probe_queue_.end(), it->second.file_path),
					   probe_queue_.end());
			thumbs_after_probe_.erase(id);
			clips_by_id_.erase(it);
		}
	}
	save_index();
	notify_changed();
	return static_cast<int>(moved.size());
}

bool ClipIndexManager::remove_from_index(const std::string &id)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(id);
		if (it == clips_by_id_.end()) return false;
		id_by_path_.erase(it->second.file_path);
		probe_queue_.erase(std::remove(probe_queue_.begin(), probe_queue_.end(), it->second.file_path),
				   probe_queue_.end());
		thumbs_after_probe_.erase(id);
		clips_by_id_.erase(it);
	}
	save_index();
	notify_changed();
	return true;
}

void ClipIndexManager::scan_directory(const std::string &dir_path)
{
	QDir dir(QString::fromStdString(dir_path));
	QFileInfoList files;
	if (!dir_path.empty() && dir.exists()) {
		const QStringList filters{"*.mp4", "*.mkv"};
		files = dir.entryInfoList(filters, QDir::Files, QDir::Time);
		// L-02b: include per-game subfolders, one level deep.
		for (const auto &sub : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
			files += QDir(sub.absoluteFilePath()).entryInfoList(filters, QDir::Files, QDir::Time);
		}
	}
	const QString root_dir = dir.absolutePath();

	bool modified = false;

	for (const auto &fi : files) {
		std::string abs_path = fi.absoluteFilePath().toStdString();

		std::lock_guard<std::mutex> lock(mutex_);
		auto it = id_by_path_.find(abs_path);
		if (it == id_by_path_.end()) {
			// A clip may have been deleted since the directory listing.
			if (!QFileInfo::exists(fi.absoluteFilePath())) continue;
			// New clip discovered. L-01: no ffprobe here (it blocked the UI for seconds on big
			// folders); duration/resolution come from the background probe queue.
			ClipMetadata meta = basic_file_info(abs_path);
			if (!probed_paths_.count(abs_path)) {
				probe_queue_.push_back(abs_path);
			}
			meta.id = generate_clip_id(abs_path, meta.created_at);
			meta.file_name = fi.fileName().toStdString();
			if (meta.display_title.empty()) {
				meta.display_title = fi.completeBaseName().toStdString();
			}
			if (fi.fileName().contains("_clip_") || fi.fileName().contains("Exported")) {
				meta.is_exported = true;
			}
			meta.is_missing = false;

			// Game categorization
			QString fn = fi.fileName();
			if (fn.contains("CS2", Qt::CaseInsensitive) || fn.contains("csgo", Qt::CaseInsensitive) || fn.contains("Counter-Strike", Qt::CaseInsensitive)) {
				meta.game_name = "Counter-Strike 2";
				meta.game_id = "cs2";
			} else if (fi.absolutePath() != root_dir) {
				meta.game_name = fi.dir().dirName().toStdString(); // per-game folder
				meta.game_id = meta.game_name;
			} else {
				meta.game_name.clear(); // L-02b: shown as a localized "Other recordings"
				meta.game_id = "other";
			}

			// Request thumbnail
			std::string hash = QCryptographicHash::hash(QByteArray::fromRawData(abs_path.data(), static_cast<int>(abs_path.size())), QCryptographicHash::Md5).toHex().toStdString();
			std::string thumb_candidate = to_utf8((to_path(get_thumbnail_cache_dir()) / ("thumb_" + hash + ".jpg")));
			if (QFile::exists(QString::fromStdString(thumb_candidate))) {
				meta.thumbnail_path = thumb_candidate;
			}

			clips_by_id_[meta.id] = meta;
			id_by_path_[abs_path] = meta.id;
			modified = true;
		} else {
			auto &existing = clips_by_id_[it->second];
			// L-01: an earlier run quit before its probe finished.
			if (existing.duration_seconds <= 0.0 && !probed_paths_.count(abs_path) && !probes_running_.count(abs_path) &&
			    std::find(probe_queue_.begin(), probe_queue_.end(), abs_path) == probe_queue_.end()) {
				probe_queue_.push_back(abs_path);
			}
			uint64_t current_size = static_cast<uint64_t>(fi.size());
			if (existing.file_size_bytes != current_size && current_size > 0) {
				existing.file_size_bytes = current_size;
				modified = true;
			}
		}
	}

	// Check missing files
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (auto &[id, clip] : clips_by_id_) {
			const bool missing = !QFileInfo::exists(QString::fromStdString(clip.file_path));
			if (clip.is_missing != missing) {
				clip.is_missing = missing;
				modified = true;
			}
		}
	}

	if (modified) {
		save_index();
		notify_changed();
	}
	start_next_probes();
}

size_t ClipIndexManager::pending_probe_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return probe_queue_.size() + probes_running_.size();
}

void ClipIndexManager::start_next_probes()
{
	QString ffprobe_bin;
	for (;;) {
		std::string path;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (test_mode_ || probe_queue_.empty() || probes_running_.size() >= kMaxProbeJobs) {
				return;
			}
			path = probe_queue_.front();
			probe_queue_.pop_front();
			probes_running_.insert(path);
			probed_paths_.insert(path);
		}
		if (ffprobe_bin.isEmpty()) {
			ffprobe_bin = ffprobe_override_.isEmpty() ? ClipExportService::find_ffprobe_executable()
								   : ffprobe_override_;
		}
		if (ffprobe_bin.isEmpty() || !QCoreApplication::instance()) {
			std::vector<std::string> waiting;
			{
				std::lock_guard<std::mutex> lock(mutex_);
				probes_running_.clear();
				probe_queue_.clear();
				for (const auto &[waiting_path, callbacks] : probe_callbacks_) {
					waiting.push_back(waiting_path);
				}
			}
			for (const auto &waiting_path : waiting) {
				run_probe_callbacks(waiting_path);
			}
			return;
		}

		auto *proc = new QProcess();
		QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
				 [this, proc, path](int exit_code, QProcess::ExitStatus status) {
					 const QByteArray out = (exit_code == 0 && status == QProcess::NormalExit)
									? proc->readAllStandardOutput()
									: QByteArray();
					 proc->deleteLater();
					 on_probe_finished(path, out);
				 });
		QObject::connect(proc, &QProcess::errorOccurred, [this, proc, path](QProcess::ProcessError err) {
			if (err != QProcess::FailedToStart) {
				return; // finished() follows for crashes/timeouts
			}
			proc->deleteLater();
			on_probe_finished(path, QByteArray());
		});
		QStringList args;
		args << "-v" << "quiet" << "-print_format" << "json" << "-show_format" << "-show_streams"
		     << QString::fromStdString(path);
		proc->start(ffprobe_bin, args);
		// A hung ffprobe must not hold a slot forever; kill() ends in finished() above.
		QTimer::singleShot(10000, proc, [proc]() { proc->kill(); });
	}
}

void ClipIndexManager::on_probe_finished(const std::string &file_path, const QByteArray &json)
{
	std::string thumb_id;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		probes_running_.erase(file_path);
		auto pit = id_by_path_.find(file_path);
		if (pit != id_by_path_.end()) {
			auto cit = clips_by_id_.find(pit->second);
			if (cit != clips_by_id_.end() && !json.isEmpty()) {
				apply_probe_json(cit->second, json);
			}
			if (thumbs_after_probe_.erase(pit->second)) {
				thumb_id = pit->second;
			}
		}
	}
	if (!thumb_id.empty()) {
		request_thumbnail(thumb_id, true);
	}
	run_probe_callbacks(file_path);
	schedule_batched_notify();
	start_next_probes();
}

void ClipIndexManager::queue_probe(const std::string &file_path)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (probes_running_.count(file_path)) {
		return;
	}
	const auto queued = std::find(probe_queue_.begin(), probe_queue_.end(), file_path);
	if (queued != probe_queue_.end()) {
		probe_queue_.erase(queued);
	}
	probe_queue_.push_front(file_path); // a fresh save goes before a library scan
}

void ClipIndexManager::when_probed(const std::string &file_path, std::function<void(const ClipMetadata &)> callback)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		const bool pending = probes_running_.count(file_path) ||
				     std::find(probe_queue_.begin(), probe_queue_.end(), file_path) != probe_queue_.end();
		probe_callbacks_[file_path].push_back(std::move(callback));
		if (pending && !test_mode_) {
			return;
		}
	}
	run_probe_callbacks(file_path);
}

void ClipIndexManager::run_probe_callbacks(const std::string &file_path)
{
	std::vector<std::function<void(const ClipMetadata &)>> callbacks;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = probe_callbacks_.find(file_path);
		if (it == probe_callbacks_.end()) {
			return;
		}
		callbacks = std::move(it->second);
		probe_callbacks_.erase(it);
	}
	for (const auto &callback : callbacks) {
		// Re-read each time: an earlier callback may have changed the clip.
		if (const auto clip = get_clip_by_path(file_path)) {
			callback(*clip);
		}
	}
}

void ClipIndexManager::schedule_batched_notify()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (batch_notify_scheduled_) {
			return;
		}
		batch_notify_scheduled_ = true;
	}
	// L-01: one save + one UI rebuild per batch instead of one per probed file.
	QTimer::singleShot(kProbeBatchMs, QCoreApplication::instance(), [this]() {
		{
			std::lock_guard<std::mutex> lock(mutex_);
			batch_notify_scheduled_ = false;
		}
		save_index();
		notify_changed();
	});
}

ClipMetadata ClipIndexManager::register_new_replay(const std::string &file_path, const GameIdentity &identity)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = id_by_path_.find(file_path);
		if (it != id_by_path_.end()) {
			auto cit = clips_by_id_.find(it->second);
			if (cit != clips_by_id_.end()) {
				return cit->second;
			}
		}
	}

	QFileInfo fi(QString::fromStdString(file_path));
	int64_t now_sec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	ClipMetadata meta = basic_file_info(file_path);
	meta.id = generate_clip_id(file_path, now_sec);
	meta.file_path = file_path;
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.created_at = now_sec;
	meta.is_missing = false;

	// Use the game name even if the process is gone (pid == 0), e.g. the game exited
	// while the replay was being saved.
	if (!identity.game_name.empty()) {
		meta.game_id = identity.game_name;
		meta.game_name = identity.game_name;
	} else {
		meta.game_id = "other";
		meta.game_name.clear();
	}

	add_or_update_clip(meta);
	queue_probe(file_path);
	request_thumbnail(meta.id, true); // waits for the probe (duration)
	start_next_probes();
	return meta;
}

ClipMetadata ClipIndexManager::register_smart_clip(const std::string &file_path,
                                                 const GameIdentity &identity,
                                                 const std::string &event_type,
                                                 const std::string &event_description,
                                                 const std::string &provider,
                                                 const std::string &rule_id,
                                                 int64_t event_timestamp,
                                                 double highlight_marker_sec)
{
	QFileInfo fi(QString::fromStdString(file_path));
	int64_t now_sec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	ClipMetadata meta = basic_file_info(file_path);
	meta.id = generate_clip_id(file_path, now_sec);
	meta.file_path = file_path;
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.created_at = now_sec;
	meta.is_missing = false;

	// Use the game name even if the process is gone (pid == 0), e.g. the game exited
	// while the replay was being saved.
	if (!identity.game_name.empty()) {
		meta.game_id = identity.game_name;
		meta.game_name = identity.game_name;
	} else {
		meta.game_id = "other";
		meta.game_name.clear();
	}

	meta.is_smart_clip = true;
	meta.smart_event_type = event_type;
	meta.smart_event_description = event_description;
	meta.smart_provider = provider;
	meta.smart_rule_id = rule_id;
	meta.smart_event_timestamp = event_timestamp > 0 ? event_timestamp : (now_sec * 1000);
	meta.highlight_marker_sec = highlight_marker_sec;

	add_or_update_clip(meta);
	queue_probe(file_path);
	request_thumbnail(meta.id, true); // waits for the probe (duration)
	start_next_probes();
	return meta;
}

ClipMetadata ClipIndexManager::register_exported_clip(const std::string &file_path,
                                                     const std::string &source_clip_id,
                                                     const std::string &game_name)
{
	QFileInfo fi(QString::fromStdString(file_path));
	int64_t now_sec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	ClipMetadata meta = basic_file_info(file_path);
	meta.id = generate_clip_id(file_path, now_sec);
	meta.file_path = file_path;
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.created_at = now_sec;
	meta.is_exported = true;
	meta.source_clip_id = source_clip_id;
	meta.is_missing = false;
	meta.game_name = logic::normalize_stored_game_name(game_name);
	meta.game_id = meta.game_name.empty() ? std::string("other") : meta.game_name;

	add_or_update_clip(meta);
	queue_probe(file_path);
	request_thumbnail(meta.id, true); // waits for the probe (duration)
	start_next_probes();
	return meta;
}

void ClipIndexManager::request_thumbnail(const std::string &clip_id, bool priority)
{
	std::string file_path;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(clip_id);
		if (it == clips_by_id_.end()) return;
		file_path = it->second.file_path;
		if (!it->second.thumbnail_path.empty() && QFile::exists(QString::fromStdString(it->second.thumbnail_path))) {
			notify_thumbnail_ready(clip_id, it->second.thumbnail_path);
			return;
		}

		if (pending_thumbnails_.find(clip_id) != pending_thumbnails_.end()) {
			return; // Thumbnail extraction already in flight
		}
		if (test_mode_ || file_path.empty()) return;
		// L-01: the 40% seek needs the duration; the probe finishing re-requests this thumbnail.
		if (it->second.duration_seconds <= 0.0 &&
		    (probes_running_.count(file_path) ||
		     std::find(probe_queue_.begin(), probe_queue_.end(), file_path) != probe_queue_.end())) {
			thumbs_after_probe_.insert(clip_id);
			return;
		}
		if (pending_thumbnails_.size() >= kMaxThumbnailJobs) {
			// L-07: opening the library must not start one ffmpeg per clip.
			if (std::find(thumbnail_queue_.begin(), thumbnail_queue_.end(), clip_id) == thumbnail_queue_.end()) {
				if (priority) {
					thumbnail_queue_.push_front(clip_id);
				} else {
					thumbnail_queue_.push_back(clip_id);
				}
			}
			return;
		}
	}

	std::string hash = QCryptographicHash::hash(QByteArray::fromRawData(file_path.data(), static_cast<int>(file_path.size())), QCryptographicHash::Md5).toHex().toStdString();
	std::string thumb_path = to_utf8((to_path(get_thumbnail_cache_dir()) / ("thumb_" + hash + ".jpg")));

	if (QFile::exists(QString::fromStdString(thumb_path))) {
		{
			std::lock_guard<std::mutex> lock(mutex_);
			clips_by_id_[clip_id].thumbnail_path = thumb_path;
		}
		notify_thumbnail_ready(clip_id, thumb_path);
		return;
	}

	QString ffmpeg_bin = ClipExportService::find_ffmpeg_executable();
	if (ffmpeg_bin.isEmpty()) return;

	{
		std::lock_guard<std::mutex> lock(mutex_);
		pending_thumbnails_.insert(clip_id);
	}

	auto *proc = new QProcess();
	auto cleanup = [this, proc, clip_id]() {
		std::string next_id;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			pending_thumbnails_.erase(clip_id);
			if (!thumbnail_queue_.empty()) {
				next_id = thumbnail_queue_.front();
				thumbnail_queue_.pop_front();
			}
		}
		proc->deleteLater();
		if (!next_id.empty()) {
			request_thumbnail(next_id, false);
		}
	};

	QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
		[this, cleanup, clip_id, thumb_path](int exit_code) {
			if (exit_code == 0 && QFile::exists(QString::fromStdString(thumb_path))) {
				{
					std::lock_guard<std::mutex> lock(mutex_);
					auto it = clips_by_id_.find(clip_id);
					if (it != clips_by_id_.end()) {
						it->second.thumbnail_path = thumb_path;
					}
				}
				notify_thumbnail_ready(clip_id, thumb_path);
			}
			cleanup();
		});

	QObject::connect(proc, &QProcess::errorOccurred, [cleanup](QProcess::ProcessError) {
		cleanup();
	});

	// L-07: a frame from ~40% of the clip (the start is often a black loading screen), the most
	// representative of the next 30 frames, scaled keeping the aspect ratio.
	double seek_sec = 1.0;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = clips_by_id_.find(clip_id);
		if (it != clips_by_id_.end() && it->second.duration_seconds > 3.0) {
			seek_sec = it->second.duration_seconds * 0.4;
		}
	}
	QStringList args;
	args << "-y" << "-ss" << QString::number(seek_sec, 'f', 2) << "-i" << QString::fromStdString(file_path)
	     << "-vf" << "thumbnail=30,scale=480:-2,format=yuvj420p" << "-frames:v" << "1" << "-update" << "1"
	     << QString::fromStdString(thumb_path);

	(void)priority;
	proc->start(ffmpeg_bin, args);
}

ClipMetadata ClipIndexManager::basic_file_info(const std::string &file_path)
{
	ClipMetadata meta;
	meta.file_path = file_path;

	QFileInfo fi(QString::fromStdString(file_path));
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.file_size_bytes = static_cast<uint64_t>(fi.size());
	meta.created_at = fi.lastModified().toSecsSinceEpoch();
	return meta;
}

bool ClipIndexManager::apply_probe_json(ClipMetadata &meta, const QByteArray &json)
{
	QJsonDocument doc = QJsonDocument::fromJson(json);
	if (!doc.isObject()) {
		return false;
	}

	QJsonObject root = doc.object();
	QJsonObject fmt = root["format"].toObject();
	if (fmt.contains("duration")) {
		meta.duration_seconds = fmt["duration"].toString().toDouble();
	}
	if (fmt.contains("size")) {
		meta.file_size_bytes = fmt["size"].toString().toULongLong();
	}

	int audio_tracks = 0;
	QJsonArray streams = root["streams"].toArray();
	for (const auto &s_val : streams) {
		QJsonObject stream = s_val.toObject();
		QString c_type = stream["codec_type"].toString();
		if (c_type == "video") {
			meta.width = stream["width"].toInt(0);
			meta.height = stream["height"].toInt(0);
			meta.video_codec = stream["codec_name"].toString().toStdString();
			QString r_fps = stream["r_frame_rate"].toString();
			if (!r_fps.isEmpty()) {
				auto parts = r_fps.split('/');
				if (parts.size() == 2 && parts[1].toInt() > 0) {
					meta.fps = static_cast<int>(std::round(parts[0].toDouble() / parts[1].toDouble()));
				} else {
					meta.fps = r_fps.toInt();
				}
			}
		} else if (c_type == "audio") {
			audio_tracks++;
		}
	}

	if (audio_tracks > 0) {
		meta.audio_track_count = audio_tracks;
	}

	return true;
}

bool ClipIndexManager::move_to_recycle_bin(const std::string &file_path)
{
	QString qpath = QString::fromStdString(file_path);
	if (!QFile::exists(qpath)) {
		return true;
	}

	// Try Qt built-in moveToTrash first
	if (QFile::moveToTrash(qpath)) {
		return true;
	}

#if defined(_WIN32)
	QString native_path = QDir::toNativeSeparators(qpath);
	std::wstring wpath = native_path.toStdWString();
	wpath.push_back(L'\0'); // Double null-terminated string required for SHFILEOPSTRUCTW

	SHFILEOPSTRUCTW op = {0};
	op.wFunc = FO_DELETE;
	op.pFrom = wpath.c_str();
	op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;

	int res = SHFileOperationW(&op);
	return (res == 0 && !op.fAnyOperationsAborted);
#else
	return QFile::remove(qpath);
#endif
}

bool ClipIndexManager::recycle_bin_accepts(const std::string &file_path, uint64_t size_bytes)
{
#if defined(_WIN32)
	const std::wstring wpath = QDir::toNativeSeparators(QString::fromStdString(file_path)).toStdWString();
	wchar_t mount[MAX_PATH] = {0};
	wchar_t volume[64] = {0};
	if (!GetVolumePathNameW(wpath.c_str(), mount, MAX_PATH) ||
	    !GetVolumeNameForVolumeMountPointW(mount, volume, 64)) {
		return false;
	}
	const std::wstring vol(volume); // mount-point name with the volume GUID in braces
	const auto b = vol.find(L'{');
	const auto e = vol.find(L'}');
	if (b == std::wstring::npos || e == std::wstring::npos || e < b) {
		return false;
	}
	const std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\BitBucket\\Volume\\" +
				 vol.substr(b, e - b + 1);
	DWORD nuke = 0;
	DWORD capacity_mb = 0;
	DWORD sz = sizeof(DWORD);
	if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"NukeOnDelete", RRF_RT_REG_DWORD, nullptr, &nuke, &sz) ==
		    ERROR_SUCCESS &&
	    nuke != 0) {
		return false;
	}
	sz = sizeof(DWORD);
	if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"MaxCapacity", RRF_RT_REG_DWORD, nullptr, &capacity_mb, &sz) !=
	    ERROR_SUCCESS) {
		return false; // no Recycle Bin on this volume (e.g. a USB stick)
	}
	return size_bytes / (1024ULL * 1024ULL) < capacity_mb;
#else
	(void)file_path;
	(void)size_bytes;
	return false;
#endif
}

logic::CleanupPlan ClipIndexManager::plan_size_limit(uint64_t limit_bytes, const std::string &protected_id) const
{
	std::vector<logic::CleanupCandidate> candidates;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		candidates.reserve(clips_by_id_.size());
		for (const auto &[id, clip] : clips_by_id_) {
			candidates.push_back({id, clip.file_size_bytes, clip.created_at, clip.is_favorite, clip.is_missing});
		}
	}
	return logic::plan_library_cleanup(std::move(candidates), limit_bytes, protected_id);
}

int ClipIndexManager::enforce_size_limit(uint64_t limit_bytes, const std::string &protected_id)
{
	const auto plan = plan_size_limit(limit_bytes, protected_id);
	int moved = 0;
	for (const auto &id : plan.ids) {
		const auto clip = get_clip_by_id(id);
		if (!clip) continue;
		if (test_mode_ || !recycle_bin_accepts(clip->file_path, clip->file_size_bytes)) {
			Logger::warning("UX-07b: not moving " + clip->file_path +
					" (Recycle Bin unavailable or too small; PlayTape never deletes permanently).");
			continue;
		}
		if (delete_clip(id, true)) {
			++moved;
			Logger::info("UX-07b: library over the limit, moved to the Recycle Bin: " + clip->file_path);
		}
	}
	return moved;
}

void ClipIndexManager::enforce_size_limit_async(uint64_t limit_bytes, const std::string &protected_id,
						 std::function<void(int)> done)
{
	if (cleanup_running_.load()) {
		return; // the next save plans again
	}
	std::vector<ClipMetadata> chosen;
	for (const auto &id : plan_size_limit(limit_bytes, protected_id).ids) {
		if (const auto clip = get_clip_by_id(id)) {
			chosen.push_back(*clip);
		}
	}
	if (chosen.empty() || test_mode_) {
		if (done) done(0); // test mode: nothing is moved
		return;
	}
	if (cleanup_thread_.joinable()) {
		cleanup_thread_.join(); // already finished
	}
	cleanup_running_ = true;
	cleanup_thread_ = std::thread([this, chosen = std::move(chosen), done = std::move(done)]() {
#if defined(_WIN32)
		const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
#endif
		std::vector<std::string> moved;
		for (const auto &clip : chosen) {
			if (!recycle_bin_accepts(clip.file_path, clip.file_size_bytes) ||
			    !move_to_recycle_bin(clip.file_path)) {
				Logger::warning("UX-07b: not moving " + clip.file_path +
						" (Recycle Bin unavailable or too small; PlayTape never deletes permanently).");
				continue;
			}
			Logger::info("UX-07b: library over the limit, moved to the Recycle Bin: " + clip.file_path);
			moved.push_back(clip.id);
		}
#if defined(_WIN32)
		if (SUCCEEDED(com)) CoUninitialize();
#endif
		post_to_main([this, moved = std::move(moved), done]() {
			for (const auto &id : moved) {
				remove_from_index(id);
			}
			if (done) done(static_cast<int>(moved.size()));
		});
		cleanup_running_ = false;
	});
}

bool ClipIndexManager::load_index()
{
	if (index_file_path_.empty() || !QFile::exists(QString::fromStdString(index_file_path_))) {
		return false;
	}

	QFile file(QString::fromStdString(index_file_path_));
	if (!file.open(QIODevice::ReadOnly)) {
		Logger::warning("Could not open clips index file for reading: " + index_file_path_);
		return false;
	}

	QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
	file.close();

	if (!doc.isObject()) {
		Logger::warning("Clips index file format corrupt or invalid: " + index_file_path_);
		return false;
	}

	QJsonObject root = doc.object();
	QJsonArray clips_arr = root["clips"].toArray();

	clips_by_id_.clear();
	id_by_path_.clear();

	// L-02b: the whole ClipMetadata (incl. Smart Clip event + highlight marker, which the old
	// hand-written subset dropped on every restart); legacy "Inne nagrania" becomes an empty game.
	for (const auto &val : clips_arr) {
		ClipMetadata clip = ClipMetadata::from_json(val.toObject());
		if (!clip.id.empty() && !clip.file_path.empty()) {
			clips_by_id_[clip.id] = clip;
			id_by_path_[clip.file_path] = clip.id;
		}
	}

	Logger::info("Loaded " + std::to_string(clips_by_id_.size()) + " clips from index.");
	return true;
}

bool ClipIndexManager::save_index()
{
	if (index_file_path_.empty()) return false;

	QJsonObject root;
	root["version"] = 2;

	QJsonArray clips_arr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &[id, clip] : clips_by_id_) {
			clips_arr.append(clip.to_json());
		}
	}
	root["clips"] = clips_arr;
	const QByteArray json_data = QJsonDocument(root).toJson(QJsonDocument::Indented);

	// L-02b: QSaveFile writes a temp file and atomically replaces the index on commit(); the old
	// code removed the index before renaming, so a crash in between lost the whole library.
	QSaveFile file(QString::fromStdString(index_file_path_));
	if (!file.open(QIODevice::WriteOnly) || file.write(json_data) != json_data.size() || !file.commit()) {
		Logger::error("Failed to save clips index: " + index_file_path_ + " (" + file.errorString().toStdString() + ")");
		return false;
	}
	return true;
}

void ClipIndexManager::add_change_listener(void *subscriber, ClipIndexChangeListener listener)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	change_listeners_[subscriber] = listener;
}

void ClipIndexManager::remove_change_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	change_listeners_.erase(subscriber);
}

void ClipIndexManager::add_thumbnail_listener(void *subscriber, ThumbnailReadyListener listener)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	thumbnail_listeners_[subscriber] = listener;
}

void ClipIndexManager::remove_thumbnail_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	thumbnail_listeners_.erase(subscriber);
}

void ClipIndexManager::notify_changed()
{
	std::vector<ClipIndexChangeListener> listeners;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		for (auto &[sub, cb] : change_listeners_) {
			if (cb) listeners.push_back(cb);
		}
	}
	for (auto &cb : listeners) {
		cb();
	}
}

void ClipIndexManager::notify_thumbnail_ready(const std::string &clip_id, const std::string &thumb_path)
{
	std::vector<ThumbnailReadyListener> listeners;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		for (auto &[sub, cb] : thumbnail_listeners_) {
			if (cb) listeners.push_back(cb);
		}
	}
	for (auto &cb : listeners) {
		cb(clip_id, thumb_path);
	}
}

} // namespace playtape::core
