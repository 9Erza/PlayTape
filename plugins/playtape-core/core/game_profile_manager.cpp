#include "game_profile_manager.hpp"
#include "logger.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/bmem.h>
#include <util/platform.h>

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace playtape::core {

namespace {

int64_t current_epoch_seconds()
{
	return std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace

GameProfileManager &GameProfileManager::instance()
{
	static GameProfileManager s_instance;
	return s_instance;
}

std::string GameProfileManager::make_profile_id(const GameIdentity &identity)
{
	if (identity.source == GameSource::Steam && !identity.extra_id.empty()) {
		return "steam:" + identity.extra_id;
	}
	if (identity.source == GameSource::EpicGames && !identity.extra_id.empty()) {
		return "epic:" + identity.extra_id;
	}
	if (!identity.exe_name.empty()) {
		std::string exe = identity.exe_name;
		std::transform(exe.begin(), exe.end(), exe.begin(), ::tolower);
		return "exe:" + exe;
	}
	return "default";
}

bool GameProfileManager::initialize()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing GameProfileManager...");
	initialized_ = true;

	// Resolve storage path
	if (profiles_path_.empty()) {
		if (!obs_current_module()) {
			profiles_path_ = (std::filesystem::temp_directory_path() / "playtape_test_profiles.json").string();
		} else {
			char *path = obs_module_config_path("profiles.json");
			if (path) {
				profiles_path_ = path;
				bfree(path);
			} else {
				profiles_path_ = (std::filesystem::temp_directory_path() / "playtape_profiles.json").string();
			}
		}
	}

	// Load existing profiles or initialize default
	bool loaded = false;
	obs_data_t *data = obs_data_create_from_json_file(profiles_path_.c_str());
	if (data) {
		const char *active_id = obs_data_get_string(data, "active_profile_id");
		if (active_id && *active_id) {
			active_profile_id_ = active_id;
		}

		obs_data_array_t *arr = obs_data_get_array(data, "profiles");
		if (arr) {
			size_t count = obs_data_array_count(arr);
			for (size_t i = 0; i < count; ++i) {
				obs_data_t *item = obs_data_array_item(arr, i);
				GameProfile p;
				p.profile_id = obs_data_get_string(item, "profile_id");
				p.game_name = obs_data_get_string(item, "game_name");
				p.exe_name = obs_data_get_string(item, "exe_name");
				p.scene_name = obs_data_get_string(item, "scene_name");
				p.replay_seconds = static_cast<uint32_t>(obs_data_get_int(item, "replay_seconds"));
				p.notes = obs_data_get_string(item, "notes");
				p.created_at = obs_data_get_int(item, "created_at");
				p.updated_at = obs_data_get_int(item, "updated_at");

				if (!p.profile_id.empty()) {
					profiles_[p.profile_id] = p;
				}
				obs_data_release(item);
			}
			obs_data_array_release(arr);
			loaded = true;
		}
		obs_data_release(data);
		Logger::info("GameProfileManager: Loaded " + std::to_string(profiles_.size()) +
		             " profiles from " + profiles_path_);
	}

	// Always ensure at least default profile exists
	if (profiles_.find("default") == profiles_.end()) {
		GameProfile def;
		def.profile_id = "default";
		def.game_name = "Domyślny profil gry";
		def.exe_name = "";
		def.scene_name = "PlayTape - Domyślna";
		def.replay_seconds = 60;
		def.created_at = current_epoch_seconds();
		def.updated_at = def.created_at;
		profiles_["default"] = def;
		if (active_profile_id_.empty()) {
			active_profile_id_ = "default";
		}
	}

	if (!loaded) {
		// Save initial default configuration
		// Unlock mutex temporarily while calling save()
		obs_data_t *root = obs_data_create();
		obs_data_set_string(root, "active_profile_id", active_profile_id_.c_str());
		obs_data_array_t *arr = obs_data_array_create();
		for (const auto &[id, p] : profiles_) {
			obs_data_t *item = obs_data_create();
			obs_data_set_string(item, "profile_id", p.profile_id.c_str());
			obs_data_set_string(item, "game_name", p.game_name.c_str());
			obs_data_set_string(item, "exe_name", p.exe_name.c_str());
			obs_data_set_string(item, "scene_name", p.scene_name.c_str());
			obs_data_set_int(item, "replay_seconds", p.replay_seconds);
			obs_data_set_string(item, "notes", p.notes.c_str());
			obs_data_set_int(item, "created_at", p.created_at);
			obs_data_set_int(item, "updated_at", p.updated_at);
			obs_data_array_push_back(arr, item);
			obs_data_release(item);
		}
		obs_data_set_array(root, "profiles", arr);
		obs_data_array_release(arr);

		size_t last_slash = profiles_path_.find_last_of("/\\");
		if (last_slash != std::string::npos) {
			std::string dir = profiles_path_.substr(0, last_slash);
			os_mkdirs(dir.c_str());
		}
		obs_data_save_json_safe(root, profiles_path_.c_str(), "tmp", "bak");
		obs_data_release(root);
	}

	return true;
}

void GameProfileManager::teardown()
{
	save();
	std::lock_guard<std::mutex> lock(mutex_);
	profiles_.clear();
	initialized_ = false;

	std::lock_guard<std::mutex> lk(listeners_mutex_);
	listeners_.clear();
}

bool GameProfileManager::load()
{
	std::lock_guard<std::mutex> lock(mutex_);
	obs_data_t *data = obs_data_create_from_json_file(profiles_path_.c_str());
	if (!data) {
		return false;
	}

	profiles_.clear();
	const char *active_id = obs_data_get_string(data, "active_profile_id");
	if (active_id && *active_id) {
		active_profile_id_ = active_id;
	}

	obs_data_array_t *arr = obs_data_get_array(data, "profiles");
	if (arr) {
		size_t count = obs_data_array_count(arr);
		for (size_t i = 0; i < count; ++i) {
			obs_data_t *item = obs_data_array_item(arr, i);
			GameProfile p;
			p.profile_id = obs_data_get_string(item, "profile_id");
			p.game_name = obs_data_get_string(item, "game_name");
			p.exe_name = obs_data_get_string(item, "exe_name");
			p.scene_name = obs_data_get_string(item, "scene_name");
			p.replay_seconds = static_cast<uint32_t>(obs_data_get_int(item, "replay_seconds"));
			p.notes = obs_data_get_string(item, "notes");
			p.created_at = obs_data_get_int(item, "created_at");
			p.updated_at = obs_data_get_int(item, "updated_at");

			if (!p.profile_id.empty()) {
				profiles_[p.profile_id] = p;
			}
			obs_data_release(item);
		}
		obs_data_array_release(arr);
	}
	obs_data_release(data);
	return true;
}

bool GameProfileManager::save() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	obs_data_t *root = obs_data_create();
	obs_data_set_string(root, "active_profile_id", active_profile_id_.c_str());

	obs_data_array_t *arr = obs_data_array_create();
	for (const auto &[id, p] : profiles_) {
		obs_data_t *item = obs_data_create();
		obs_data_set_string(item, "profile_id", p.profile_id.c_str());
		obs_data_set_string(item, "game_name", p.game_name.c_str());
		obs_data_set_string(item, "exe_name", p.exe_name.c_str());
		obs_data_set_string(item, "scene_name", p.scene_name.c_str());
		obs_data_set_int(item, "replay_seconds", p.replay_seconds);
		obs_data_set_string(item, "notes", p.notes.c_str());
		obs_data_set_int(item, "created_at", p.created_at);
		obs_data_set_int(item, "updated_at", p.updated_at);
		obs_data_array_push_back(arr, item);
		obs_data_release(item);
	}
	obs_data_set_array(root, "profiles", arr);
	obs_data_array_release(arr);

	size_t last_slash = profiles_path_.find_last_of("/\\");
	if (last_slash != std::string::npos) {
		std::string dir = profiles_path_.substr(0, last_slash);
		os_mkdirs(dir.c_str());
	}

	bool success = obs_data_save_json_safe(root, profiles_path_.c_str(), "tmp", "bak");
	obs_data_release(root);

	if (success) {
		Logger::debug("GameProfileManager: Profiles saved successfully to: " + profiles_path_);
	} else {
		Logger::warning("GameProfileManager: Failed to save profiles to: " + profiles_path_);
	}
	return success;
}

std::vector<GameProfile> GameProfileManager::profiles() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<GameProfile> list;
	list.reserve(profiles_.size());
	for (const auto &[id, p] : profiles_) {
		list.push_back(p);
	}
	return list;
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

std::optional<GameProfile> GameProfileManager::find_profile_for_game(const GameIdentity &identity) const
{
	std::string id = make_profile_id(identity);
	return find_profile(id);
}

std::optional<GameProfile> GameProfileManager::find_profile_by_scene(const std::string &scene_name) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	for (const auto &[id, p] : profiles_) {
		if (p.scene_name == scene_name) {
			return p;
		}
	}
	return std::nullopt;
}

GameProfile GameProfileManager::get_or_create_profile_for_game(const GameIdentity &identity)
{
	std::string id = make_profile_id(identity);
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(id);
		if (it != profiles_.end()) {
			return it->second;
		}
	}

	// Create new profile
	GameProfile p;
	p.profile_id = id;
	p.game_name = identity.game_name.empty() ? identity.exe_name : identity.game_name;
	p.exe_name = identity.exe_name;
	p.scene_name = "PlayTape - " + p.game_name;
	p.replay_seconds = 60;
	p.created_at = current_epoch_seconds();
	p.updated_at = p.created_at;

	save_or_update_profile(p);
	return p;
}

bool GameProfileManager::save_or_update_profile(const GameProfile &profile)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		GameProfile updated = profile;
		updated.updated_at = current_epoch_seconds();
		if (updated.created_at == 0) {
			updated.created_at = updated.updated_at;
		}
		profiles_[profile.profile_id] = updated;
	}
	save();
	return true;
}

bool GameProfileManager::delete_profile(const std::string &profile_id)
{
	if (profile_id == "default") {
		Logger::warning("GameProfileManager: Cannot delete default profile.");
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
	}
	save();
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
	GameProfile def;
	def.profile_id = "default";
	def.game_name = "Domyślny profil gry";
	def.scene_name = "PlayTape - Domyślna";
	return def;
}

void GameProfileManager::set_active_profile_id(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mutex_);
	active_profile_id_ = id;
}

std::string GameProfileManager::ensure_scene_for_profile(GameProfile &profile)
{
	if (profile.scene_name.empty()) {
		profile.scene_name = "PlayTape - " + (profile.game_name.empty() ? "Domyślna" : profile.game_name);
	}

	if (!obs_initialized()) {
		return profile.scene_name;
	}

	obs_source_t *existing = obs_get_source_by_name(profile.scene_name.c_str());
	if (existing) {
		obs_scene_t *sc = obs_scene_from_source(existing);
		obs_source_release(existing);
		if (sc) {
			return profile.scene_name;
		}
	}

	// Create new OBS scene
	obs_scene_t *new_scene = obs_scene_create(profile.scene_name.c_str());
	if (new_scene) {
		Logger::info("GameProfileManager: Created new OBS scene: " + profile.scene_name);
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "capture_mode", "any");
		if (!profile.exe_name.empty()) {
			obs_data_set_int(settings, "window_priority", 2); // WINDOW_PRIORITY_EXE
		}
		obs_source_t *gc = obs_source_create("game_capture", "Przechwytywanie gry", settings, nullptr);
		obs_data_release(settings);
		if (gc) {
			obs_scene_add(new_scene, gc);
			obs_source_release(gc);
		}
		obs_frontend_save();
	}

	return profile.scene_name;
}

bool GameProfileManager::apply_profile(const std::string &profile_id)
{
	GameProfile profile;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			Logger::warning("GameProfileManager: Cannot apply unknown profile: " + profile_id);
			return false;
		}
		active_profile_id_ = profile_id;
		profile = it->second;
	}

	ensure_scene_for_profile(profile);

	if (obs_initialized()) {
		obs_source_t *scene_src = obs_get_source_by_name(profile.scene_name.c_str());
		if (scene_src) {
			obs_frontend_set_current_scene(scene_src);
			obs_source_release(scene_src);
		}
	}

	save();
	notify_listeners(profile);
	Logger::info("GameProfileManager: Applied profile '" + profile.profile_id + "' (Scene: " + profile.scene_name + ")");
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
	std::vector<ProfileChangeCallback> cbs;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		for (const auto &[sub, cb] : listeners_) {
			if (cb) cbs.push_back(cb);
		}
	}
	for (auto &cb : cbs) {
		cb(profile);
	}
}

} // namespace playtape::core
