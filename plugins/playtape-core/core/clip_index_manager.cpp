#include "clip_index_manager.hpp"
#include "path_utils.hpp"
#include "clip_export_service.hpp"
#include "logger.hpp"
#include "main_thread.hpp"
#include "config.hpp"
#include "playtape/logic/clip_naming.hpp"
#include "playtape/logic/ffprobe_output.hpp"
#include "playtape/logic/grid_layout.hpp"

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

#include <string_view>

#include <algorithm>
#include <chrono>

namespace playtape::core {

namespace {

std::string to_lower_str(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), ::tolower);
	return s;
}

bool matches_source(const ClipMetadata &clip, ClipSourceFilter filter)
{
	switch (filter) {
	case ClipSourceFilter::ManualOnly:
		return !clip.is_smart_clip;
	case ClipSourceFilter::SmartOnly:
		return clip.is_smart_clip;
	default:
		return true;
	}
}

bool has_named_game(const ClipMetadata &clip) { return !clip.is_missing && !clip.game_name.empty(); }

// Empty, "all" or the legacy Polish label mean every game.
bool is_all_games(const std::string &game)
{
	for (const char *all : {"", "all", "wszystkie gry"}) {
		if (game == all) return true;
	}
	return false;
}

// game: lower case; empty or "all" means every game.
bool matches_game(const ClipMetadata &clip, const std::string &game)
{
	if (game == ClipIndexManager::kOtherGamesFilter) return clip.game_name.empty();
	return is_all_games(game) || to_lower_str(clip.game_name) == game;
}

// query: lower case; searched in the title (or file name), the file name and the game.
bool matches_query(const ClipMetadata &clip, const std::string &query)
{
	if (query.empty()) return true;
	const std::string &title = clip.display_title.empty() ? clip.file_name : clip.display_title;
	for (const std::string *field : {&title, &clip.file_name, &clip.game_name}) {
		if (to_lower_str(*field).find(query) != std::string::npos) return true;
	}
	return false;
}

// Calendar days, the same grouping as the library headers ("Today", "Yesterday", ...).
bool matches_date(const ClipMetadata &clip, ClipDateFilter filter, const QDate &today)
{
	if (filter == ClipDateFilter::All || clip.created_at <= 0) return true;
	const QDate day = QDateTime::fromSecsSinceEpoch(clip.created_at).date();
	const auto group = logic::date_group_for_days_ago(day.daysTo(today));
	switch (filter) {
	case ClipDateFilter::Today:
		return group == logic::DateGroup::Today;
	case ClipDateFilter::Yesterday:
		return group == logic::DateGroup::Yesterday;
	case ClipDateFilter::Last7Days:
		return group <= logic::DateGroup::LastWeek;
	case ClipDateFilter::Last30Days:
		return group <= logic::DateGroup::LastMonth;
	default:
		return true;
	}
}

struct FilterContext {
	const ClipFilterOptions &options;
	std::string query; // lower case
	std::string game;  // lower case
	QDate today;
};

bool matches_filters(const ClipMetadata &clip, const FilterContext &ctx)
{
	if (clip.is_missing) return false;
	if (ctx.options.favorites_only && !clip.is_favorite) return false;
	if (!matches_source(clip, ctx.options.source_filter)) return false;
	if (!matches_game(clip, ctx.game)) return false;
	return matches_query(clip, ctx.query) && matches_date(clip, ctx.options.date_filter, ctx.today);
}

std::string sort_title(const ClipMetadata &clip)
{
	return to_lower_str(clip.display_title.empty() ? clip.file_name : clip.display_title);
}

bool newest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.created_at > b.created_at; }
bool oldest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.created_at < b.created_at; }
bool longest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.duration_seconds > b.duration_seconds; }
bool shortest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.duration_seconds < b.duration_seconds; }
bool largest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.file_size_bytes > b.file_size_bytes; }
bool smallest_first(const ClipMetadata &a, const ClipMetadata &b) { return a.file_size_bytes < b.file_size_bytes; }
bool title_ascending(const ClipMetadata &a, const ClipMetadata &b) { return sort_title(a) < sort_title(b); }
bool title_descending(const ClipMetadata &a, const ClipMetadata &b) { return sort_title(a) > sort_title(b); }

using ClipLess = bool (*)(const ClipMetadata &, const ClipMetadata &);
struct SortRule {
	ClipSortMode mode;
	ClipLess less;
};
constexpr SortRule kSortRules[] = {
	{ClipSortMode::NewestFirst, newest_first},   {ClipSortMode::OldestFirst, oldest_first},
	{ClipSortMode::DurationDesc, longest_first}, {ClipSortMode::DurationAsc, shortest_first},
	{ClipSortMode::SizeDesc, largest_first},     {ClipSortMode::SizeAsc, smallest_first},
	{ClipSortMode::NameAsc, title_ascending},    {ClipSortMode::NameDesc, title_descending},
};


void apply_game_identity(ClipMetadata &meta, const GameIdentity &identity)
{
	// Use the game name even if the process is gone (pid == 0), e.g. the game exited
	// while the replay was being saved.
	if (!identity.game_name.empty()) {
		meta.game_id = identity.game_name;
		meta.game_name = identity.game_name;
	} else {
		meta.game_id = "other";
		meta.game_name.clear();
	}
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
	std::sort(result.begin(), result.end(), newest_first); // default: newest first
	return result;
}

std::vector<ClipMetadata> ClipIndexManager::get_filtered_clips(const ClipFilterOptions &options) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	const FilterContext ctx{options, to_lower_str(options.search_query),
				to_lower_str(options.game_filter.empty() ? options.game_name : options.game_filter),
				QDate::currentDate()};
	std::vector<ClipMetadata> result;
	for (const auto &[id, clip] : clips_by_id_) {
		if (matches_filters(clip, ctx)) {
			result.push_back(clip);
		}
	}
	sort_clips(result, options.sort_mode);
	return result;
}

void ClipIndexManager::sort_clips(std::vector<ClipMetadata> &result, ClipSortMode mode)
{
	for (const auto &rule : kSortRules) {
		if (rule.mode == mode) {
			std::sort(result.begin(), result.end(), rule.less);
			return;
		}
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
	std::unordered_set<std::string> seen;
	for (const auto &[id, clip] : clips_by_id_) {
		if (has_named_game(clip) && seen.insert(clip.game_name).second) {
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

ClipMetadata ClipIndexManager::new_registered_clip(const std::string &file_path) const
{
	const QFileInfo fi(QString::fromStdString(file_path));
	const int64_t now_sec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	ClipMetadata meta = basic_file_info(file_path);
	meta.id = generate_clip_id(file_path, now_sec);
	meta.file_path = file_path;
	meta.file_name = fi.fileName().toStdString();
	meta.display_title = fi.completeBaseName().toStdString();
	meta.created_at = now_sec;
	meta.is_missing = false;
	return meta;
}

// PERF-03: the clip is indexed at once; duration and thumbnail follow in the background.
void ClipIndexManager::finish_registration(const ClipMetadata &meta)
{
	add_or_update_clip(meta);
	queue_probe(meta.file_path);
	request_thumbnail(meta.id, true); // waits for the probe (duration)
	start_next_probes();
}

ClipMetadata ClipIndexManager::register_new_replay(const std::string &file_path, const GameIdentity &identity)
{
	if (const auto existing = get_clip_by_path(file_path)) {
		return *existing;
	}
	ClipMetadata meta = new_registered_clip(file_path);
	apply_game_identity(meta, identity);
	finish_registration(meta);
	return meta;
}

ClipMetadata ClipIndexManager::register_smart_clip(const std::string &file_path, const GameIdentity &identity,
						   const SmartClipEvent &event)
{
	ClipMetadata meta = new_registered_clip(file_path);
	apply_game_identity(meta, identity);
	meta.is_smart_clip = true;
	meta.smart_event_type = event.type;
	meta.smart_event_description = event.description;
	meta.smart_provider = event.provider;
	meta.smart_rule_id = event.rule_id;
	meta.smart_event_timestamp = event.timestamp > 0 ? event.timestamp : (meta.created_at * 1000);
	meta.highlight_marker_sec = event.highlight_marker_sec;
	finish_registration(meta);
	return meta;
}

ClipMetadata ClipIndexManager::register_exported_clip(const std::string &file_path,
						      const std::string &source_clip_id,
						      const std::string &game_name)
{
	ClipMetadata meta = new_registered_clip(file_path);
	meta.is_exported = true;
	meta.source_clip_id = source_clip_id;
	meta.game_name = logic::normalize_stored_game_name(game_name);
	meta.game_id = meta.game_name.empty() ? std::string("other") : meta.game_name;
	finish_registration(meta);
	return meta;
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
	logic::ProbeInfo info;
	if (!logic::parse_ffprobe_output(std::string_view(json.constData(), static_cast<size_t>(json.size())), info)) {
		return false;
	}

	if (info.duration_seconds) {
		meta.duration_seconds = *info.duration_seconds;
	}
	if (info.size_bytes) {
		meta.file_size_bytes = *info.size_bytes;
	}
	if (info.video) {
		meta.width = info.video->width;
		meta.height = info.video->height;
		meta.video_codec = info.video->codec;
		if (info.video->fps) {
			meta.fps = *info.video->fps;
		}
	}
	if (info.audio_tracks > 0) {
		meta.audio_track_count = info.audio_tracks;
	}

	return true;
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
