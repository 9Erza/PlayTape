#pragma once

#include "clip_metadata.hpp"
#include "game_identity.hpp"
#include "playtape/logic/library_cleanup.hpp"

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <mutex>
#include <optional>
#include <functional>

class QByteArray;

namespace playtape::core {

enum class ClipSortMode {
	NewestFirst = 0,
	OldestFirst = 1,
	DurationDesc = 2,
	DurationAsc = 3,
	SizeDesc = 4,
	SizeAsc = 5,
	NameAsc = 6,
	NameDesc = 7,
	TitleAsc = NameAsc,
	TitleDesc = NameDesc
};

enum class ClipDateFilter {
	All = 0,
	Today = 1,
	Yesterday = 2,
	Last7Days = 3,
	Last30Days = 4
};

enum class ClipSourceFilter {
	All = 0,
	ManualOnly = 1,
	SmartOnly = 2
};

struct ClipFilterOptions {
	std::string search_query;
	std::string game_filter; // Empty or "all" for all games
	std::string game_name;   // Alias for game_filter
	ClipDateFilter date_filter = ClipDateFilter::All;
	ClipSourceFilter source_filter = ClipSourceFilter::All;
	ClipSortMode sort_mode = ClipSortMode::NewestFirst;
	bool favorites_only = false;

	bool operator==(const ClipFilterOptions &) const = default;
};

using ClipIndexChangeListener = std::function<void()>;
using ThumbnailReadyListener = std::function<void(const std::string &clip_id, const std::string &thumb_path)>;

class ClipIndexManager {
public:
	static ClipIndexManager &instance();

	bool initialize(const std::string &custom_storage_dir = "");
	void shutdown();
	bool is_initialized() const { return initialized_; }

	void set_test_mode(bool test_mode) { test_mode_ = test_mode; }
	bool is_test_mode() const { return test_mode_; }

	// Retrieval
	std::vector<ClipMetadata> get_all_clips() const;
	std::vector<ClipMetadata> get_filtered_clips(const ClipFilterOptions &options) const;
	std::optional<ClipMetadata> get_clip_by_id(const std::string &id) const;
	std::optional<ClipMetadata> get_clip_by_path(const std::string &path) const;
	std::vector<std::string> get_distinct_games() const; // named games only
	bool has_clips_without_game() const;                 // L-02b: the "Other recordings" filter entry
	// L-02b: ClipFilterOptions::game_filter value that matches clips without a game.
	static constexpr const char *kOtherGamesFilter = "__other__";
	size_t total_clip_count() const;
	uint64_t total_library_size_bytes() const;

	// Mutations
	bool add_or_update_clip(const ClipMetadata &clip);
	bool set_favorite(const std::string &id, bool favorite);
	// UX-27: one index save and one UI notification for a whole selection.
	int set_favorites(const std::vector<std::string> &ids, bool favorite);
	bool set_display_title(const std::string &id, const std::string &title);
	bool delete_clip(const std::string &id, bool move_to_trash = true);
	// UX-27: bulk deletion keeps the same Recycle Bin guarantees; failed ids are reported.
	int delete_clips(const std::vector<std::string> &ids, std::vector<std::string> *failed_ids = nullptr);
	bool remove_from_index(const std::string &id);
	bool remove_clip(const std::string &id) { return remove_from_index(id); }
	void verify_clip_files();
	static void sort_clips(std::vector<ClipMetadata> &clips, ClipSortMode mode);

	// Ingestion & Scanning
	void scan_directory(const std::string &dir_path);
	ClipMetadata register_new_replay(const std::string &file_path,
	                                 const GameIdentity &identity = GameIdentity());
	ClipMetadata register_smart_clip(const std::string &file_path,
	                                 const GameIdentity &identity,
	                                 const std::string &event_type,
	                                 const std::string &event_description,
	                                 const std::string &provider = "",
	                                 const std::string &rule_id = "",
	                                 int64_t event_timestamp = 0,
	                                 double highlight_marker_sec = -1.0);
	ClipMetadata register_exported_clip(const std::string &file_path,
	                                    const std::string &source_clip_id,
	                                    const std::string &game_name);

	// Thumbnail generation
	void request_thumbnail(const std::string &clip_id, bool priority = false);
	std::string get_thumbnail_cache_dir() const;

	// Technical file probing
	static ClipMetadata probe_file_technical_info(const std::string &file_path);
	// L-01: size/date only, no ffprobe (used by scan_directory; ffprobe runs later in the background).
	static ClipMetadata basic_file_info(const std::string &file_path);
	// L-01: fills duration/resolution/codec/fps/audio tracks from `ffprobe -print_format json` output.
	static bool apply_probe_json(ClipMetadata &meta, const QByteArray &json);
	// L-01: files waiting for (or running) a background ffprobe.
	size_t pending_probe_count() const;
	static bool move_to_recycle_bin(const std::string &file_path);
	// UX-07b: true only when Windows will really recycle this file (the volume has a Recycle Bin,
	// "delete immediately" is off and the file fits its capacity) - never a silent permanent delete.
	static bool recycle_bin_accepts(const std::string &file_path, uint64_t size_bytes);

	// UX-07b: library size limit (0 = off). plan_* only computes, enforce_* moves the chosen clips
	// to the Recycle Bin and returns how many were moved.
	logic::CleanupPlan plan_size_limit(uint64_t limit_bytes, const std::string &protected_id = {}) const;
	int enforce_size_limit(uint64_t limit_bytes, const std::string &protected_id = {});

	// Persistence
	bool load_index();
	bool save_index();
	std::string index_file_path() const { return index_file_path_; }

	// Listeners
	void add_change_listener(void *subscriber, ClipIndexChangeListener listener);
	void remove_change_listener(void *subscriber);
	void add_thumbnail_listener(void *subscriber, ThumbnailReadyListener listener);
	void remove_thumbnail_listener(void *subscriber);

private:
	ClipIndexManager();
	~ClipIndexManager();

	void notify_changed();
	void start_next_probes();
	void on_probe_finished(const std::string &file_path, const QByteArray &json);
	void schedule_batched_notify();
	void notify_thumbnail_ready(const std::string &clip_id, const std::string &thumb_path);
	std::string generate_clip_id(const std::string &file_path, int64_t timestamp) const;

	bool initialized_ = false;
	bool test_mode_ = false;
	std::string storage_dir_;
	std::string index_file_path_;

	mutable std::mutex mutex_;
	std::unordered_map<std::string, ClipMetadata> clips_by_id_;
	std::unordered_map<std::string, std::string> id_by_path_;
	std::unordered_set<std::string> pending_thumbnails_;
	// L-07: at most kMaxThumbnailJobs ffmpeg processes at a time; the rest wait here.
	static constexpr size_t kMaxThumbnailJobs = 2;
	std::deque<std::string> thumbnail_queue_;
	// L-01: background ffprobe for clips found by scan_directory (file paths), at most
	// kMaxProbeJobs processes at a time; results are saved and announced in batches.
	static constexpr size_t kMaxProbeJobs = 2;
	static constexpr int kProbeBatchMs = 500;
	std::deque<std::string> probe_queue_;
	std::unordered_set<std::string> probes_running_;
	std::unordered_set<std::string> probed_paths_;     // probed this session (also failures)
	std::unordered_set<std::string> thumbs_after_probe_; // clip ids whose thumbnail waits for the duration
	bool batch_notify_scheduled_ = false;

	std::mutex listeners_mutex_;
	std::unordered_map<void *, ClipIndexChangeListener> change_listeners_;
	std::unordered_map<void *, ThumbnailReadyListener> thumbnail_listeners_;
};

} // namespace playtape::core
