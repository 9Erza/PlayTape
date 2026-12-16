#pragma once

#include <obs.hpp>

#include <cstring>

// Game Capture (in-process hooking) no longer exists in PlayTape. Saved sources of that type are
// rewritten to native Window Capture before libobs loads them; OBSBasic::LoadData calls this.
// Fail closed: only an explicitly chosen window is carried over. "Any fullscreen", hotkey or an
// unreadable setup becomes a window capture with no window, which records nothing. It never becomes
// a display capture.
namespace playtape::core {

namespace detail {

inline bool targets_one_window(obs_data_t *legacy)
{
	const char *mode = obs_data_get_string(legacy, "capture_mode");
	if (*mode) {
		return std::strcmp(mode, "window") == 0;
	}
	// Pre-"capture_mode" settings stored a flag; a missing flag meant "any fullscreen application".
	return obs_data_has_user_value(legacy, "capture_any_fullscreen") &&
	       !obs_data_get_bool(legacy, "capture_any_fullscreen");
}

inline bool bool_or(obs_data_t *data, const char *key, bool fallback)
{
	return obs_data_has_user_value(data, key) ? obs_data_get_bool(data, key) : fallback;
}

inline OBSDataAutoRelease window_capture_settings(obs_data_t *legacy)
{
	constexpr long long kPriorityExecutable = 2; // WINDOW_PRIORITY_EXE, the same enum in both sources
	constexpr long long kMethodWgc = 2;          // METHOD_WGC

	OBSDataAutoRelease settings = obs_data_create();
	if (targets_one_window(legacy)) {
		obs_data_set_string(settings, "window", obs_data_get_string(legacy, "window"));
	}
	obs_data_set_int(settings, "priority",
			 obs_data_has_user_value(legacy, "priority") ? obs_data_get_int(legacy, "priority")
								     : kPriorityExecutable);
	obs_data_set_int(settings, "method", kMethodWgc);
	obs_data_set_bool(settings, "cursor", bool_or(legacy, "capture_cursor", true));
	obs_data_set_bool(settings, "client_area", true);
	obs_data_set_bool(settings, "capture_audio", bool_or(legacy, "capture_audio", false));
	return settings;
}

} // namespace detail

/** Rewrites every Game Capture entry of a saved "sources" array; returns how many were changed. */
inline int migrate_game_capture_sources(obs_data_array_t *sources)
{
	int migrated = 0;
	const size_t count = obs_data_array_count(sources);
	for (size_t index = 0; index < count; ++index) {
		OBSDataAutoRelease source = obs_data_array_item(sources, index);
		if (std::strcmp(obs_data_get_string(source, "id"), "game_capture") != 0) {
			continue;
		}
		OBSDataAutoRelease legacy = obs_data_get_obj(source, "settings");
		OBSDataAutoRelease settings = detail::window_capture_settings(legacy);
		obs_data_set_string(source, "id", "window_capture");
		obs_data_set_string(source, "versioned_id", "window_capture");
		obs_data_set_obj(source, "settings", settings);
		++migrated;
	}
	if (migrated > 0) {
		blog(LOG_INFO, "[PlayTape] Migrated %d Game Capture source(s) to Window Capture", migrated);
	}
	return migrated;
}

} // namespace playtape::core
