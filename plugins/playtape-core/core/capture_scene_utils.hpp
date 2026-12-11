#pragma once

// OBS scene helpers for CaptureStateManager (C-03: PlayTape only touches sources it created).
// Main thread only, like every OBS scene call.

#include "playtape/logic/capture_source_plan.hpp"

#include <obs.h>

#include <string>
#include <vector>

namespace playtape::core {

bool is_playtape_managed_source(obs_source_t *source);
void mark_playtape_managed(obs_source_t *source);

// Holds a reference to the profile's scene and releases it on scope exit. With an empty or
// unknown scene name it falls back to the current scene when `fallback_to_current` is set.
class ProfileScene {
public:
	ProfileScene(const std::string &scene_name, bool fallback_to_current);
	~ProfileScene();
	ProfileScene(const ProfileScene &) = delete;
	ProfileScene &operator=(const ProfileScene &) = delete;

	obs_scene_t *get() const { return scene_; }

private:
	obs_source_t *source_ = nullptr;
	obs_scene_t *scene_ = nullptr;
};

struct CaptureItem {
	obs_sceneitem_t *item = nullptr;
	logic::CaptureSourceEntry entry;
};

// Every game/window/display capture item of the scene, in scene order.
std::vector<CaptureItem> list_capture_items(obs_scene_t *scene);
// The capture item PlayTape created (nullptr when none); foreign capture sources are ignored.
obs_sceneitem_t *find_managed_capture_item(obs_scene_t *scene);

} // namespace playtape::core
