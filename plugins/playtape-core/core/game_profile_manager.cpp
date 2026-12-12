#include "game_profile_manager.hpp"
#include "core_text.hpp"
#include "game_profile_match.hpp"
#include "path_utils.hpp"
#include "logger.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/bmem.h>

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <filesystem>

namespace fs = std::filesystem;

namespace playtape::core {

namespace {

int64_t current_epoch_seconds()
{
	return std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
}

std::wstring to_lower_wstring(std::wstring_view str)
{
	std::wstring res;
	res.reserve(str.size());
	for (wchar_t ch : str) {
		res.push_back(::towlower(ch));
	}
	return res;
}

// "steam:730" / "epic:Fortnite" for games a store identifies; empty otherwise.
std::string store_profile_id(const GameIdentity &identity)
{
	if (identity.extra_id.empty()) {
		return {};
	}
	if (identity.source == GameSource::Steam) {
		return "steam:" + identity.extra_id;
	}
	return identity.source == GameSource::EpicGames ? "epic:" + identity.extra_id : std::string{};
}

std::string default_profiles_path()
{
	if (!obs_current_module()) {
		return to_utf8(fs::temp_directory_path() / "playtape_test_profiles.json");
	}
	char *path = obs_module_config_path("profiles.json");
	if (!path) {
		return to_utf8(fs::temp_directory_path() / "playtape_profiles.json");
	}
	std::string result = path;
	bfree(path);
	return result;
}

} // namespace

GameProfileManager &GameProfileManager::instance()
{
	static GameProfileManager s_instance;
	return s_instance;
}

std::string GameProfileManager::compute_path_hash(const std::wstring &path)
{
	if (path.empty()) {
		return "00000000";
	}
	std::wstring norm = to_lower_wstring(path);
	for (auto &wc : norm) {
		if (wc == L'\\') wc = L'/';
	}
	// FNV-1a 32-bit hash
	uint32_t hash = 2166136261u;
	for (wchar_t wc : norm) {
		hash ^= static_cast<uint32_t>(wc & 0xFF);
		hash *= 16777619u;
		hash ^= static_cast<uint32_t>((wc >> 8) & 0xFF);
		hash *= 16777619u;
	}
	char buf[16];
	snprintf(buf, sizeof(buf), "%08x", hash);
	return std::string(buf);
}

std::string GameProfileManager::make_profile_id(const GameIdentity &identity)
{
	std::string store_id = store_profile_id(identity);
	if (!store_id.empty()) {
		return store_id;
	}
	if (identity.exe_name.empty()) {
		return "default";
	}
	std::string exe = identity.exe_name;
	std::transform(exe.begin(), exe.end(), exe.begin(),
		       [](unsigned char ch) { return static_cast<char>(::tolower(ch)); });
	if (identity.exe_path.empty()) {
		return "exe:" + exe;
	}
	return "exe:" + exe + ":" + compute_path_hash(to_path(identity.exe_path).parent_path().wstring());
}

bool GameProfileManager::initialize()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing GameProfileManager...");
	initialized_ = true;
	if (profiles_path_.empty()) {
		profiles_path_ = default_profiles_path();
	}
	if (load_stored_profiles()) {
		save();
	}

	Logger::info("GameProfileManager: Loaded " + std::to_string(profiles_.size()) +
		     " profiles from " + profiles_path_);
	return true;
}

// Returns true when the file should be written again (migration or a missing default profile).
bool GameProfileManager::load_stored_profiles()
{
	StoredProfiles stored = read_profiles(profiles_path_);
	for (auto &[id, profile] : stored.profiles) {
		profiles_[id] = std::move(profile);
	}
	if (!stored.active_id.empty()) {
		active_profile_id_ = stored.active_id;
	}

	bool changed = stored.migrated;
	if (profiles_.find("default") == profiles_.end()) {
		profiles_["default"] = default_game_profile(current_epoch_seconds());
		changed = true;
	}
	if (profiles_.find(active_profile_id_) == profiles_.end()) {
		active_profile_id_ = "default";
	}
	return changed;
}

void GameProfileManager::teardown()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!initialized_) {
		return;
	}

	save();
	profiles_.clear();
	initialized_ = false;
	Logger::info("GameProfileManager torn down.");
}

bool GameProfileManager::save() const
{
	if (profiles_path_.empty()) {
		return false;
	}
	const bool success = write_profiles(profiles_path_, active_profile_id_, profiles_);
	if (success) {
		Logger::debug("GameProfileManager: Profiles saved successfully to: " + profiles_path_);
	} else {
		Logger::error("GameProfileManager: Failed to save profiles to: " + profiles_path_);
	}
	return success;
}

std::vector<GameProfile> GameProfileManager::profiles() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<GameProfile> res;
	res.reserve(profiles_.size());
	for (const auto &[id, p] : profiles_) {
		res.push_back(p);
	}
	return res;
}

std::optional<GameProfile> GameProfileManager::find_profile(const std::string &profile_id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = profiles_.find(profile_id);
	if (it != profiles_.end()) {
		return it->second;
	}
	return std::nullopt;
}

std::optional<GameProfile> GameProfileManager::find_profile_for_game(const GameIdentity &identity)
{
	std::lock_guard<std::mutex> lock(mutex_);

	const std::string id = make_profile_id(identity);
	auto it = profiles_.find(id);
	if (it != profiles_.end()) {
		return it->second;
	}
	if (const auto same_folder = profile_in_same_folder(profiles_, identity)) {
		return profiles_.at(*same_folder);
	}
	return match_by_exe_name(identity, id);
}

std::optional<GameProfile> GameProfileManager::match_by_exe_name(const GameIdentity &identity,
								 const std::string &new_id)
{
	const auto key = only_profile_with_exe(profiles_, identity);
	if (!key) {
		return std::nullopt;
	}
	switch (classify_exe_match(profiles_.at(*key), identity)) {
	case ExeMatch::Moved:
		return relocate_profile(*key, new_id, identity);
	case ExeMatch::Same:
		return profiles_.at(*key);
	case ExeMatch::OtherGame:
		break;
	}
	return std::nullopt;
}

GameProfile GameProfileManager::relocate_profile(const std::string &old_id, const std::string &new_id,
						 const GameIdentity &identity)
{
	// A copy, not a reference: the old entry is erased before the new one is stored.
	GameProfile moved = profiles_.at(old_id);
	Logger::info("Game relocation detected for '" + moved.game_name + "'. Updating install directory.");
	moved.profile_id = new_id;
	moved.install_dir = install_dir_of(identity);
	moved.updated_at = current_epoch_seconds();

	profiles_.erase(old_id);
	profiles_[new_id] = moved;
	if (active_profile_id_ == old_id) {
		active_profile_id_ = new_id;
	}
	save();
	return moved;
}

GameProfile GameProfileManager::get_or_create_profile_for_game(const GameIdentity &identity)
{
	const auto existing = find_profile_for_game(identity);

	std::lock_guard<std::mutex> lock(mutex_);
	if (existing) {
		GameProfile &profile = profiles_[existing->profile_id];
		profile.updated_at = current_epoch_seconds();
		return profile;
	}

	const GameProfile p = new_game_profile(identity, make_profile_id(identity), current_epoch_seconds());
	profiles_[p.profile_id] = p;
	save();

	Logger::info("GameProfileManager: Created new profile '" + p.profile_id +
		     "' for '" + p.game_name + "' (Capture: " + capture_method_to_string(p.capture_method) +
		     ", Aspect: " + aspect_ratio_mode_to_string(p.aspect_ratio_mode) + ")");
	return p;
}

bool GameProfileManager::save_or_update_profile(const GameProfile &profile)
{
	if (profile.profile_id.empty()) {
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(mutex_);
		GameProfile p = profile;
		p.updated_at = current_epoch_seconds();
		profiles_[p.profile_id] = p;
		save();
	}

	notify_listeners(profile);
	return true;
}

bool GameProfileManager::delete_profile(const std::string &profile_id)
{
	if (profile_id == "default") {
		Logger::warning("Cannot delete default profile.");
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		profiles_.erase(it);
		if (active_profile_id_ == profile_id) {
			active_profile_id_ = "default";
		}
		save();
	}

	auto def = find_profile("default");
	if (def.has_value()) {
		notify_listeners(*def);
	}
	return true;
}

std::string GameProfileManager::active_profile_id() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return active_profile_id_;
}

GameProfile GameProfileManager::active_profile() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = profiles_.find(active_profile_id_);
	if (it != profiles_.end()) {
		return it->second;
	}
	if (!profiles_.empty()) {
		return profiles_.begin()->second;
	}
	GameProfile fallback;
	fallback.profile_id = "default";
	fallback.game_name = core_text("PlayTape.Profiles.DefaultGame", "Gra domyślna");
	fallback.scene_name = "PlayTape - Scena domyślna"; // PT_NO_LOC: OBS scene identifier
	return fallback;
}

void GameProfileManager::set_active_profile_id(const std::string &id)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(id);
		if (it != profiles_.end()) {
			active_profile_id_ = id;
			to_notify = it->second;
		} else {
			return;
		}
		save();
	}
	notify_listeners(to_notify);
}

bool GameProfileManager::is_profile_pinned(const std::string &profile_id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = profiles_.find(profile_id);
	if (it != profiles_.end()) {
		return it->second.is_pinned;
	}
	return false;
}

// Changes one stored profile, saves it and tells the listeners (outside the lock).
bool GameProfileManager::modify_profile(const std::string &profile_id, const ProfileEdit &edit)
{
	GameProfile changed;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		edit(it->second);
		it->second.updated_at = current_epoch_seconds();
		changed = it->second;
		save();
	}
	notify_listeners(changed);
	return true;
}

void GameProfileManager::set_profile_pinned(const std::string &profile_id, bool pinned)
{
	if (modify_profile(profile_id, [pinned](GameProfile &p) { p.is_pinned = pinned; })) {
		Logger::info("GameProfileManager: Profile '" + profile_id +
			     "' pin status set to: " + (pinned ? "PINNED" : "UNPINNED"));
	}
}

bool GameProfileManager::update_capture_method(const std::string &profile_id, CaptureMethod method)
{
	const bool updated = modify_profile(profile_id, [method](GameProfile &p) {
		p.capture_method = method;
		p.active_capture_method = method;
		p.manual_override = true;
	});
	if (updated) {
		Logger::info("GameProfileManager: Profile '" + profile_id +
			     "' capture method updated to: " + capture_method_to_string(method));
	}
	return updated;
}

bool GameProfileManager::update_active_capture_method(const std::string &profile_id, CaptureMethod method)
{
	const bool updated = modify_profile(profile_id, [method](GameProfile &p) {
		p.capture_method = method;
		p.active_capture_method = method;
	});
	if (updated) {
		Logger::info("GameProfileManager: Profile '" + profile_id + "' automatic capture method: " +
			     capture_method_to_string(method));
	}
	return updated;
}

bool GameProfileManager::update_aspect_ratio_mode(const std::string &profile_id, AspectRatioMode mode)
{
	const bool updated = modify_profile(profile_id, [mode](GameProfile &p) {
		p.aspect_ratio_mode = mode;
		p.manual_override = true;
	});
	if (updated) {
		Logger::info("GameProfileManager: Profile '" + profile_id +
			     "' aspect ratio mode updated to: " + aspect_ratio_mode_to_string(mode));
	}
	return updated;
}

std::string GameProfileManager::ensure_scene_for_profile(GameProfile &profile)
{
	if (!obs_initialized()) {
		return profile.scene_name;
	}

	if (profile.scene_name.empty()) {
		profile.scene_name = "PlayTape - " + profile.game_name;
	}

	// Check if scene exists
	obs_source_t *existing = obs_get_source_by_name(profile.scene_name.c_str());
	if (existing) {
		obs_source_release(existing);
		return profile.scene_name;
	}

	// Create new scene
	obs_scene_t *scene = obs_scene_create(profile.scene_name.c_str());
	if (scene) {
		Logger::info("GameProfileManager: Created new OBS scene '" + profile.scene_name + "'");
		obs_scene_release(scene);
	} else {
		Logger::error("GameProfileManager: Failed to create OBS scene '" + profile.scene_name + "'");
	}

	return profile.scene_name;
}

bool GameProfileManager::apply_profile(const std::string &profile_id)
{
	auto p_opt = find_profile(profile_id);
	if (!p_opt.has_value()) {
		return false;
	}

	GameProfile p = *p_opt;
	ensure_scene_for_profile(p);

	if (obs_initialized()) {
		obs_source_t *scene_source = obs_get_source_by_name(p.scene_name.c_str());
		if (scene_source) {
			obs_frontend_set_current_scene(scene_source);
			obs_source_release(scene_source);
		}
	}

	set_active_profile_id(profile_id);
	Logger::info("GameProfileManager: Applied profile '" + profile_id + "' (Scene: " + p.scene_name + ")");
	return true;
}

void GameProfileManager::add_profile_listener(void *subscriber, ProfileChangeCallback cb)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_[subscriber] = std::move(cb);
}

void GameProfileManager::remove_profile_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_.erase(subscriber);
}

void GameProfileManager::notify_listeners(const GameProfile &profile)
{
	std::unordered_map<void *, ProfileChangeCallback> cbs;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		cbs = listeners_;
	}
	for (const auto &[key, cb] : cbs) {
		if (cb) {
			cb(profile);
		}
	}
}

} // namespace playtape::core
