// ClipIndexManager: deleting clips and the library size limit (UX-07b, UX-27, PERF-03).
// Nothing here ever deletes permanently: clips go to the Recycle Bin or stay.
#include "clip_index_manager.hpp"
#include "logger.hpp"
#include "main_thread.hpp"

#include <QFile>

#if defined(_WIN32)
#include <windows.h>
#include <objbase.h>
#endif

#include <algorithm>

namespace playtape::core {

namespace {

constexpr const char *kBinUnavailableNote = " (Recycle Bin unavailable or too small; PlayTape never deletes permanently).";


bool discard_file(const std::string &path, bool move_to_trash)
{
	if (path.empty()) return true;
	if (move_to_trash) return ClipIndexManager::move_to_recycle_bin(path);
	QFile::remove(QString::fromStdString(path));
	return true;
}

void log_not_moved(const std::string &path)
{
	Logger::warning("UX-07b: not moving " + path + kBinUnavailableNote);
}

// Worker thread: Recycle Bin calls only, and only when Windows will really recycle the file.
bool trash_if_accepted(const ClipMetadata &clip)
{
	if (!ClipIndexManager::recycle_bin_accepts(clip.file_path, clip.file_size_bytes)) return false;
	return ClipIndexManager::move_to_recycle_bin(clip.file_path);
}

} // namespace

bool ClipIndexManager::erase_clip_locked(const std::string &id)
{
	const auto it = clips_by_id_.find(id);
	if (it == clips_by_id_.end()) return false;
	id_by_path_.erase(it->second.file_path);
	probe_queue_.erase(std::remove(probe_queue_.begin(), probe_queue_.end(), it->second.file_path),
			   probe_queue_.end());
	thumbs_after_probe_.erase(id);
	clips_by_id_.erase(it);
	return true;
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
	if (!discard_file(path, move_to_trash)) {
		Logger::error("Failed to move clip to Recycle Bin: " + path);
		return false;
	}
	return remove_from_index(id);
}

std::vector<ClipIndexManager::PendingClip>
ClipIndexManager::collect_pending_deletions(const std::vector<std::string> &ids,
					    std::vector<std::string> *failed_ids) const
{
	std::vector<PendingClip> pending;
	std::lock_guard<std::mutex> lock(mutex_);
	for (const auto &id : ids) {
		const auto it = clips_by_id_.find(id);
		if (it != clips_by_id_.end()) {
			pending.push_back({id, it->second.file_path});
		} else if (failed_ids) {
			failed_ids->push_back(id);
		}
	}
	return pending;
}

// Moves the files to the Recycle Bin; returns the ids that are gone (failed ones are reported).
std::vector<std::string> ClipIndexManager::trash_pending(const std::vector<PendingClip> &pending,
							 std::vector<std::string> *failed_ids)
{
	std::vector<std::string> moved;
	for (const auto &clip : pending) {
		if (!clip.path.empty() && !move_to_recycle_bin(clip.path)) {
			if (failed_ids) failed_ids->push_back(clip.id);
			continue;
		}
		moved.push_back(clip.id);
	}
	return moved;
}

int ClipIndexManager::delete_clips(const std::vector<std::string> &ids, std::vector<std::string> *failed_ids)
{
	const auto moved = trash_pending(collect_pending_deletions(ids, failed_ids), failed_ids);
	if (moved.empty()) {
		return 0;
	}
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &id : moved) {
			erase_clip_locked(id);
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
		if (!erase_clip_locked(id)) return false;
	}
	save_index();
	notify_changed();
	return true;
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
	int moved = 0;
	for (const auto &id : plan_size_limit(limit_bytes, protected_id).ids) {
		const auto clip = get_clip_by_id(id);
		if (!clip) continue;
		if (test_mode_ || !recycle_bin_accepts(clip->file_path, clip->file_size_bytes)) {
			log_not_moved(clip->file_path);
			continue;
		}
		if (delete_clip(id, true)) {
			++moved;
			Logger::info("UX-07b: library over the limit, moved to the Recycle Bin: " + clip->file_path);
		}
	}
	return moved;
}

std::vector<ClipMetadata> ClipIndexManager::clips_chosen_for_cleanup(uint64_t limit_bytes,
								     const std::string &protected_id) const
{
	std::vector<ClipMetadata> chosen;
	for (const auto &id : plan_size_limit(limit_bytes, protected_id).ids) {
		if (const auto clip = get_clip_by_id(id)) {
			chosen.push_back(*clip);
		}
	}
	return chosen;
}

// Runs on the cleanup thread: Recycle Bin calls only; the index is updated on the main thread.
void ClipIndexManager::cleanup_worker(const std::vector<ClipMetadata> &chosen,
				      const std::function<void(int)> &done)
{
#if defined(_WIN32)
	const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
#endif
	std::vector<std::string> moved;
	for (const auto &clip : chosen) {
		if (!trash_if_accepted(clip)) {
			log_not_moved(clip.file_path);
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
}

void ClipIndexManager::enforce_size_limit_async(uint64_t limit_bytes, const std::string &protected_id,
						std::function<void(int)> done)
{
	if (cleanup_running_.load()) {
		return; // the next save plans again
	}
	auto chosen = clips_chosen_for_cleanup(limit_bytes, protected_id);
	if (chosen.empty() || test_mode_) {
		if (done) done(0); // test mode: nothing is moved
		return;
	}
	if (cleanup_thread_.joinable()) {
		cleanup_thread_.join(); // already finished
	}
	cleanup_running_ = true;
	cleanup_thread_ = std::thread([this, chosen = std::move(chosen), done = std::move(done)]() {
		cleanup_worker(chosen, done);
	});
}

} // namespace playtape::core
