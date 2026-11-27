#pragma once

#include "game_profile.hpp"
#include "game_identity.hpp"

#include <string>
#include <vector>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <functional>

namespace playtape::core {

using ProfileChangeCallback = std::function<void(const GameProfile &profile)>;

// Threading (R-04): call public methods from the Qt main thread only; see core/main_thread.hpp.
class GameProfileManager {
public:
	static GameProfileManager &instance();

	bool initialize();
	void teardown();

	bool load();
	bool save() const;

	std::vector<GameProfile> profiles() const;
	std::optional<GameProfile> find_profile(const std::string &profile_id) const;
	std::optional<GameProfile> find_profile_for_game(const GameIdentity &identity);
	std::optional<GameProfile> find_profile_by_scene(const std::string &scene_name) const;

	GameProfile get_or_create_profile_for_game(const GameIdentity &identity);
	bool save_or_update_profile(const GameProfile &profile);
	// C-01: remember an automatic capture fallback without marking it as a manual override
	bool update_active_capture_method(const std::string &profile_id, CaptureMethod method);
	bool delete_profile(const std::string &profile_id);

	std::string active_profile_id() const;
	GameProfile active_profile() const;
	void set_active_profile_id(const std::string &id);

	// Pinning: prevents unwanted auto-switching on focus changes
	bool is_profile_pinned(const std::string &profile_id) const;
	void set_profile_pinned(const std::string &profile_id, bool pinned);

	// Profile Application & Scene preparation
	bool apply_profile(const std::string &profile_id);
	std::string ensure_scene_for_profile(GameProfile &profile);

	// Capture Method & Aspect Ratio updates
	bool update_capture_method(const std::string &profile_id, CaptureMethod method);
	bool update_aspect_ratio_mode(const std::string &profile_id, AspectRatioMode mode);
	bool update_crop_settings(const std::string &profile_id, int left, int top, int right, int bottom);

	void add_profile_listener(void *subscriber, ProfileChangeCallback cb);
	void remove_profile_listener(void *subscriber);

	// Helpers
	static std::string make_profile_id(const GameIdentity &identity);
	static std::string compute_path_hash(const std::wstring &path);

	// Test hooks
	void set_custom_profiles_path(const std::string &path) { profiles_path_ = path; }

private:
	GameProfileManager() = default;
	~GameProfileManager() = default;
	GameProfileManager(const GameProfileManager &) = delete;
	GameProfileManager &operator=(const GameProfileManager &) = delete;

	void notify_listeners(const GameProfile &profile);

	mutable std::mutex mutex_;
	std::unordered_map<std::string, GameProfile> profiles_;
	std::string active_profile_id_ = "default";
	std::string profiles_path_;
	bool initialized_ = false;

	mutable std::mutex listeners_mutex_;
	std::unordered_map<void *, ProfileChangeCallback> listeners_;
};

} // namespace playtape::core
