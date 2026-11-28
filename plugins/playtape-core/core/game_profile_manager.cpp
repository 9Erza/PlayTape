#include "game_profile_manager.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "logger.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/bmem.h>
#include <util/platform.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace fs = std::filesystem;

namespace playtape::core {

namespace {

int64_t current_epoch_seconds()
{
	return std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string to_lower_string(std::string_view str)
{
	std::string res;
	res.reserve(str.size());
	for (char ch : str) {
		res.push_back(static_cast<char>(::tolower(static_cast<unsigned char>(ch))));
	}
	return res;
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
	if (identity.source == GameSource::Steam && !identity.extra_id.empty()) {
		return "steam:" + identity.extra_id;
	}
	if (identity.source == GameSource::EpicGames && !identity.extra_id.empty()) {
		return "epic:" + identity.extra_id;
	}
	if (!identity.exe_name.empty()) {
		std::string exe = to_lower_string(identity.exe_name);
		if (!identity.exe_path.empty()) {
			std::error_code ec;
			fs::path p(identity.exe_path);
			fs::path parent = p.parent_path();
			std::string hash = compute_path_hash(parent.wstring());
			return "exe:" + exe + ":" + hash;
		}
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
			profiles_path_ = to_utf8((fs::temp_directory_path() / "playtape_test_profiles.json"));
		} else {
			char *path = obs_module_config_path("profiles.json");
			if (path) {
				profiles_path_ = path;
				bfree(path);
			} else {
				profiles_path_ = to_utf8((fs::temp_directory_path() / "playtape_profiles.json"));
			}
		}
	}

	// Load existing profiles or initialize default
	bool loaded = false;
	std::string load_path = profiles_path_;
	if (!fs::exists(load_path)) {
		std::string tmp_path = profiles_path_ + ".tmp";
		if (fs::exists(tmp_path)) {
			load_path = tmp_path;
		}
	}

	obs_data_t *data = obs_data_create_from_json_file(load_path.c_str());
	bool needs_migration_save = false;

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
				p.install_dir = obs_data_get_string(item, "install_dir");
				p.scene_name = obs_data_get_string(item, "scene_name");
				p.replay_seconds = static_cast<uint32_t>(obs_data_get_int(item, "replay_seconds"));
				p.capture_method = capture_method_from_string(obs_data_get_string(item, "capture_method"));
				if (obs_data_has_user_value(item, "active_capture_method")) {
					p.active_capture_method = capture_method_from_string(obs_data_get_string(item, "active_capture_method"));
				} else {
					p.active_capture_method = p.capture_method;
				}
				p.aspect_ratio_mode = aspect_ratio_mode_from_string(obs_data_get_string(item, "aspect_ratio_mode"));
				p.crop_left = static_cast<int>(obs_data_get_int(item, "crop_left"));
				p.crop_top = static_cast<int>(obs_data_get_int(item, "crop_top"));
				p.crop_right = static_cast<int>(obs_data_get_int(item, "crop_right"));
				p.crop_bottom = static_cast<int>(obs_data_get_int(item, "crop_bottom"));
				p.auto_fit_mode = obs_data_has_user_value(item, "auto_fit_mode") ? obs_data_get_bool(item, "auto_fit_mode") : true;
				p.manual_override = obs_data_get_bool(item, "manual_override");
				p.is_pinned = obs_data_get_bool(item, "is_pinned");
				p.notes = obs_data_get_string(item, "notes");

				// Audio settings (M2-D)
				p.game_audio_volume = obs_data_has_user_value(item, "game_audio_volume")
					? static_cast<float>(obs_data_get_double(item, "game_audio_volume"))
					: 1.0f;
				p.game_audio_muted = obs_data_get_bool(item, "game_audio_muted");
				p.mic_enabled_override = obs_data_get_bool(item, "mic_enabled_override");
				p.mic_enabled = obs_data_get_bool(item, "mic_enabled");
				p.mic_volume_override = obs_data_has_user_value(item, "mic_volume_override")
					? static_cast<float>(obs_data_get_double(item, "mic_volume_override"))
					: -1.0f;
				p.system_audio_enabled = obs_data_get_bool(item, "system_audio_enabled");

				p.created_at = obs_data_get_int(item, "created_at");
				p.updated_at = obs_data_get_int(item, "updated_at");

				// Backward compatibility / Migration rules
				if (p.profile_id == "exe:cs2.exe" || (p.exe_name == "cs2.exe" && p.profile_id.rfind("steam:", 0) != 0)) {
					p.profile_id = "steam:730";
					needs_migration_save = true;
				}

				if (!p.profile_id.empty()) {
					profiles_[p.profile_id] = p;
				}
				obs_data_release(item);
			}
			obs_data_array_release(arr);
			loaded = !profiles_.empty();
		}
		obs_data_release(data);
	}

	// Always ensure default fallback profile exists
	if (profiles_.find("default") == profiles_.end()) {
		GameProfile def;
		def.profile_id = "default";
		def.game_name = core_text("PlayTape.Profiles.GenericGame", "Gra ogólna");
		def.exe_name = "";
		def.scene_name = "PlayTape - Scena domyślna"; // PT_NO_LOC: OBS scene identifier
		def.replay_seconds = 60;
		def.capture_method = CaptureMethod::GameCapture;
		def.aspect_ratio_mode = AspectRatioMode::Fit;
		def.is_pinned = false;
		def.created_at = current_epoch_seconds();
		def.updated_at = def.created_at;
		profiles_["default"] = def;
		needs_migration_save = true;
	}

	if (profiles_.find(active_profile_id_) == profiles_.end()) {
		active_profile_id_ = "default";
	}

	if (needs_migration_save) {
		// Save migrated profiles
		save();
	}

	Logger::info("GameProfileManager: Loaded " + std::to_string(profiles_.size()) +
	             " profiles from " + profiles_path_);
	return true;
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

bool GameProfileManager::load()
{
	return initialize();
}

bool GameProfileManager::save() const
{
	if (profiles_path_.empty()) {
		return false;
	}

	obs_data_t *data = obs_data_create();
	obs_data_set_string(data, "active_profile_id", active_profile_id_.c_str());

	obs_data_array_t *arr = obs_data_array_create();
	for (const auto &[id, p] : profiles_) {
		obs_data_t *item = obs_data_create();
		obs_data_set_string(item, "profile_id", p.profile_id.c_str());
		obs_data_set_string(item, "game_name", p.game_name.c_str());
		obs_data_set_string(item, "exe_name", p.exe_name.c_str());
		obs_data_set_string(item, "install_dir", p.install_dir.c_str());
		obs_data_set_string(item, "scene_name", p.scene_name.c_str());
		obs_data_set_int(item, "replay_seconds", p.replay_seconds);
		obs_data_set_string(item, "capture_method", capture_method_to_string(p.capture_method));
		obs_data_set_string(item, "active_capture_method", capture_method_to_string(p.active_capture_method));
		obs_data_set_string(item, "aspect_ratio_mode", aspect_ratio_mode_to_string(p.aspect_ratio_mode));
		obs_data_set_int(item, "crop_left", p.crop_left);
		obs_data_set_int(item, "crop_top", p.crop_top);
		obs_data_set_int(item, "crop_right", p.crop_right);
		obs_data_set_int(item, "crop_bottom", p.crop_bottom);
		obs_data_set_bool(item, "auto_fit_mode", p.auto_fit_mode);
		obs_data_set_bool(item, "manual_override", p.manual_override);
		obs_data_set_bool(item, "is_pinned", p.is_pinned);
		obs_data_set_string(item, "notes", p.notes.c_str());

		// Audio settings (M2-D)
		obs_data_set_double(item, "game_audio_volume", p.game_audio_volume);
		obs_data_set_bool(item, "game_audio_muted", p.game_audio_muted);
		obs_data_set_bool(item, "mic_enabled_override", p.mic_enabled_override);
		obs_data_set_bool(item, "mic_enabled", p.mic_enabled);
		obs_data_set_double(item, "mic_volume_override", p.mic_volume_override);
		obs_data_set_bool(item, "system_audio_enabled", p.system_audio_enabled);

		obs_data_set_int(item, "created_at", p.created_at);
		obs_data_set_int(item, "updated_at", p.updated_at);

		obs_data_array_push_back(arr, item);
		obs_data_release(item);
	}

	obs_data_set_array(data, "profiles", arr);
	obs_data_array_release(arr);

	// Atomic save via temporary file
	std::string tmp_path = profiles_path_ + ".tmp";
	bool success = obs_data_save_json_safe(data, tmp_path.c_str(), "tmp", "bak");
	if (success) {
		std::error_code ec;
		fs::rename(tmp_path, profiles_path_, ec);
		if (ec) {
			// Fallback: write directly
			success = obs_data_save_json_safe(data, profiles_path_.c_str(), "tmp", "bak");
		}
	} else {
		success = obs_data_save_json_safe(data, profiles_path_.c_str(), "tmp", "bak");
	}

	obs_data_release(data);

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

	// 1. Exact match on generated ID
	std::string id = make_profile_id(identity);
	auto it = profiles_.find(id);
	if (it != profiles_.end()) {
		return it->second;
	}

	// 2. Check Steam / Epic by extra_id
	if (identity.source == GameSource::Steam && !identity.extra_id.empty()) {
		std::string steam_id = "steam:" + identity.extra_id;
		auto it_steam = profiles_.find(steam_id);
		if (it_steam != profiles_.end()) {
			return it_steam->second;
		}
	}
	if (identity.source == GameSource::EpicGames && !identity.extra_id.empty()) {
		std::string epic_id = "epic:" + identity.extra_id;
		auto it_epic = profiles_.find(epic_id);
		if (it_epic != profiles_.end()) {
			return it_epic->second;
		}
	}

	// 2b. Direct path verification (protect against FNV-1a 32-bit hash collision)
	if (!identity.exe_name.empty() && !identity.exe_path.empty()) {
		std::string lower_exe = to_lower_string(identity.exe_name);
		fs::path cur_p(identity.exe_path);
		std::string norm_target_dir = to_lower_string(to_utf8(cur_p.parent_path()));
		for (auto &c : norm_target_dir) {
			if (c == '\\') c = '/';
		}
		for (const auto &[pid, p] : profiles_) {
			if (to_lower_string(p.exe_name) == lower_exe && !p.install_dir.empty()) {
				std::string p_dir = to_lower_string(p.install_dir);
				for (auto &c : p_dir) {
					if (c == '\\') c = '/';
				}
				if (p_dir == norm_target_dir) {
					return p;
				}
			}
		}
	}

	// 3. Standalone relocation / directory move handling
	if (!identity.exe_name.empty()) {
		std::string lower_exe = to_lower_string(identity.exe_name);
		std::vector<std::string> matching_profile_ids;
		for (const auto &[pid, p] : profiles_) {
			if (to_lower_string(p.exe_name) == lower_exe) {
				matching_profile_ids.push_back(pid);
			}
		}

		// Unambiguous relocation or existing profile with this exe name
		if (matching_profile_ids.size() == 1) {
			auto &existing = profiles_[matching_profile_ids[0]];
			bool old_dir_gone = false;
			if (!existing.install_dir.empty()) {
				std::error_code ec;
				old_dir_gone = !fs::exists(existing.install_dir, ec);
			}
			bool new_path_exists = false;
			if (!identity.exe_path.empty()) {
				std::error_code ec;
				new_path_exists = fs::exists(identity.exe_path, ec);
			}

			// If directory moved or old profile lacked hash
			if (old_dir_gone && new_path_exists) {
				Logger::info("Game relocation detected for '" + existing.game_name + "'. Updating install directory.");
				std::string old_id = existing.profile_id;
				existing.profile_id = id;
				fs::path p(identity.exe_path);
				existing.install_dir = to_utf8(p.parent_path());
				existing.updated_at = current_epoch_seconds();

				// Re-insert under new ID if changed
				if (old_id != id) {
					profiles_[id] = existing;
					profiles_.erase(old_id);
					if (active_profile_id_ == old_id) {
						active_profile_id_ = id;
					}
				}
				save();
				return existing;
			}

			// Legacy profile without an install dir, or an identity without a path: we cannot
			// tell installs apart, so reuse the existing profile.
			if (existing.install_dir.empty() || identity.exe_path.empty()) {
				return existing;
			}
			// Same exe name in a different, non-relocated directory: a different game. Fall
			// through so a separate profile is created (e.g. two indie titles shipping game.exe).
		}
		// If multiple different games have the same exe_name (e.g. game.exe), DO NOT merge!
	}

	return std::nullopt;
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
	auto existing = find_profile_for_game(identity);
	if (existing.has_value()) {
		std::lock_guard<std::mutex> lock(mutex_);
		profiles_[existing->profile_id].updated_at = current_epoch_seconds();
		return profiles_[existing->profile_id];
	}

	std::lock_guard<std::mutex> lock(mutex_);
	GameProfile p;
	p.profile_id = make_profile_id(identity);
	p.game_name = identity.game_name.empty() ? identity.exe_name : identity.game_name;
	p.exe_name = identity.exe_name;
	if (!identity.exe_path.empty()) {
		try {
			fs::path path_obj(identity.exe_path);
			p.install_dir = to_utf8(path_obj.parent_path());
		} catch (...) {
			p.install_dir.clear();
		}
	}
	p.scene_name = "PlayTape - " + p.game_name;
	p.replay_seconds = 60;

	// Per-game defaults (M5-F)
	std::string lower_exe = to_lower_string(p.exe_name);
	if (lower_exe == "cs2.exe" || identity.extra_id == "730") {
		// Counter-Strike 2 default: Game Capture with 4:3 stretched
		p.capture_method = CaptureMethod::GameCapture;
		p.active_capture_method = CaptureMethod::GameCapture;
		p.aspect_ratio_mode = AspectRatioMode::Stretch;
	} else if (lower_exe == "leagueclientux.exe") {
		// League of Legends Client/Launcher: Window Capture (WGC) with Fit
		p.capture_method = CaptureMethod::WindowCapture;
		p.active_capture_method = CaptureMethod::WindowCapture;
		p.aspect_ratio_mode = AspectRatioMode::Fit;
	} else if (lower_exe == "league of legends.exe") {
		// League of Legends In-Game Match: Game Capture with Fit
		p.capture_method = CaptureMethod::GameCapture;
		p.active_capture_method = CaptureMethod::GameCapture;
		p.aspect_ratio_mode = AspectRatioMode::Fit;
	} else {
		// Other games default to Game Capture with Fit
		p.capture_method = CaptureMethod::GameCapture;
		p.active_capture_method = CaptureMethod::GameCapture;
		p.aspect_ratio_mode = AspectRatioMode::Fit;
	}

	p.crop_left = 0;
	p.crop_top = 0;
	p.crop_right = 0;
	p.crop_bottom = 0;
	p.auto_fit_mode = true;
	p.manual_override = false;
	p.is_pinned = false;
	p.created_at = current_epoch_seconds();
	p.updated_at = p.created_at;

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

void GameProfileManager::set_profile_pinned(const std::string &profile_id, bool pinned)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it != profiles_.end()) {
			it->second.is_pinned = pinned;
			it->second.updated_at = current_epoch_seconds();
			to_notify = it->second;
			save();
		} else {
			return;
		}
	}
	Logger::info("GameProfileManager: Profile '" + profile_id + "' pin status set to: " + (pinned ? "PINNED" : "UNPINNED"));
	notify_listeners(to_notify);
}

bool GameProfileManager::update_capture_method(const std::string &profile_id, CaptureMethod method)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		it->second.capture_method = method;
		it->second.active_capture_method = method;
		it->second.manual_override = true;
		it->second.updated_at = current_epoch_seconds();
		to_notify = it->second;
		save();
	}
	Logger::info("GameProfileManager: Profile '" + profile_id + "' capture method updated to: " + capture_method_to_string(method));
	notify_listeners(to_notify);
	return true;
}

bool GameProfileManager::update_active_capture_method(const std::string &profile_id, CaptureMethod method)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		it->second.capture_method = method;
		it->second.active_capture_method = method;
		it->second.updated_at = current_epoch_seconds();
		to_notify = it->second;
		save();
	}
	Logger::info("GameProfileManager: Profile '" + profile_id + "' automatic capture method: " +
		     capture_method_to_string(method));
	notify_listeners(to_notify);
	return true;
}

bool GameProfileManager::update_aspect_ratio_mode(const std::string &profile_id, AspectRatioMode mode)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		it->second.aspect_ratio_mode = mode;
		it->second.manual_override = true;
		it->second.updated_at = current_epoch_seconds();
		to_notify = it->second;
		save();
	}
	Logger::info("GameProfileManager: Profile '" + profile_id + "' aspect ratio mode updated to: " + aspect_ratio_mode_to_string(mode));
	notify_listeners(to_notify);
	return true;
}

bool GameProfileManager::update_crop_settings(const std::string &profile_id, int left, int top, int right, int bottom)
{
	GameProfile to_notify;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = profiles_.find(profile_id);
		if (it == profiles_.end()) {
			return false;
		}
		it->second.crop_left = left;
		it->second.crop_top = top;
		it->second.crop_right = right;
		it->second.crop_bottom = bottom;
		it->second.manual_override = true;
		it->second.updated_at = current_epoch_seconds();
		to_notify = it->second;
		save();
	}
	Logger::info("GameProfileManager: Profile '" + profile_id + "' crop settings updated to: [" +
	             std::to_string(left) + ", " + std::to_string(top) + ", " +
	             std::to_string(right) + ", " + std::to_string(bottom) + "]");
	notify_listeners(to_notify);
	return true;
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
