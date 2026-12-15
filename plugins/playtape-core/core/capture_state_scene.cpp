// CaptureStateManager: the OBS scene side - which capture source PlayTape adds (C-03) and how it
// is fitted to the canvas. Main thread only.
#include "capture_state_manager.hpp"
#include "capture_scene_utils.hpp"
#include "game_profile_manager.hpp"
#include "logger.hpp"
#include "window_string.hpp"

#include "playtape/logic/aspect_fit.hpp"
#include "playtape/logic/capture_source_plan.hpp"

#include <obs-frontend-api.h>

namespace playtape::core {

namespace {

struct CaptureTarget {
	const char *type_id;
	const char *name_prefix;
};

CaptureTarget capture_target_for(CaptureMethod method)
{
	switch (method) {
	case CaptureMethod::WindowCapture:
		return {"window_capture", "Okno: "};
	case CaptureMethod::DisplayCapture:
		return {"monitor_capture", "Ekran: "};
	case CaptureMethod::GameCapture:
	default:
		return {"game_capture", "Gra: "};
	}
}

// OBS window string "title:class:exe" with OBS field encoding (C-02). With an empty title/class
// OBS matches on the exe (priority = WINDOW_PRIORITY_EXE).
std::string window_string_for(const GameIdentity &identity)
{
	return format_obs_window_string(identity.window_title, identity.window_class, identity.exe_name);
}

constexpr int kWindowPriorityExe = 2;
constexpr int kWindowMethodWgc = 2; // Windows Graphics Capture

// Settings for a new or reused source; the caller releases the result.
obs_data_t *capture_settings_for(CaptureMethod method, const std::string &window_str)
{
	obs_data_t *settings = obs_data_create();
	if (method == CaptureMethod::GameCapture) {
		obs_data_set_string(settings, "capture_mode", "window");
		obs_data_set_string(settings, "window", window_str.c_str());
		obs_data_set_int(settings, "priority", kWindowPriorityExe);
		obs_data_set_bool(settings, "anti_cheat_hook", true);
		obs_data_set_bool(settings, "capture_cursor", true);
		obs_data_set_int(settings, "hook_rate", 1); // Normal hook rate
	} else if (method == CaptureMethod::WindowCapture) {
		obs_data_set_string(settings, "window", window_str.c_str());
		obs_data_set_int(settings, "priority", kWindowPriorityExe);
		obs_data_set_int(settings, "method", kWindowMethodWgc);
		obs_data_set_bool(settings, "cursor", true);
		obs_data_set_bool(settings, "client_area", true);
		obs_data_set_bool(settings, "compatibility", false);
	}
	return settings;
}

struct SourceSize {
	uint32_t width;
	uint32_t height;
};

// The OBS base canvas; 1920x1080 when OBS has no (valid) video settings yet.
SourceSize canvas_size()
{
	constexpr SourceSize kDefault{1920, 1080};
	obs_video_info ovi;
	if (!obs_initialized() || !obs_get_video_info(&ovi)) {
		return kDefault;
	}
	if (ovi.base_width == 0 || ovi.base_height == 0) {
		return kDefault;
	}
	return {ovi.base_width, ovi.base_height};
}

bool has_crop(const GameProfile &profile)
{
	for (const int edge : {profile.crop_left, profile.crop_top, profile.crop_right, profile.crop_bottom}) {
		if (edge > 0) {
			return true;
		}
	}
	return false;
}

// Applies the profile crop (or clears it) and returns the visible source size.
SourceSize apply_crop(obs_sceneitem_t *item, const GameProfile &profile, SourceSize size)
{
	obs_sceneitem_crop crop = {0, 0, 0, 0};
	if (has_crop(profile)) {
		crop = {profile.crop_left, profile.crop_top, profile.crop_right, profile.crop_bottom};
	}
	obs_sceneitem_set_crop(item, &crop);

	const float eff_w = static_cast<float>(size.width) - static_cast<float>(crop.left + crop.right);
	const float eff_h = static_cast<float>(size.height) - static_cast<float>(crop.top + crop.bottom);
	if (eff_w > 0.0f) size.width = static_cast<uint32_t>(eff_w);
	if (eff_h > 0.0f) size.height = static_cast<uint32_t>(eff_h);
	return size;
}

} // namespace

// Makes sure the profile's scene holds a PlayTape capture source of the profile's kind.
void CaptureStateManager::sync_scene_source(bool fallback_to_current)
{
	if (!obs_initialized()) {
		return;
	}
	ProfileScene scene(current_profile_.scene_name, fallback_to_current);
	if (scene.get()) {
		ensure_capture_source_in_scene(scene.get(), current_profile_, current_identity_);
	}
}

void CaptureStateManager::set_aspect_ratio_mode(AspectRatioMode mode)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		status_.aspect_mode = mode;
		current_profile_.aspect_ratio_mode = mode;
		current_profile_.manual_override = true;
	}

	if (!current_profile_.profile_id.empty()) {
		GameProfileManager::instance().update_aspect_ratio_mode(current_profile_.profile_id, mode);
	}
	if (!obs_initialized()) {
		return;
	}

	ProfileScene scene(current_profile_.scene_name, true);
	// C-03: only our own capture source, never a user source.
	obs_sceneitem_t *item = scene.get() ? find_managed_capture_item(scene.get()) : nullptr;
	obs_source_t *source = item ? obs_sceneitem_get_source(item) : nullptr;
	if (source) {
		apply_aspect_ratio_transform(item, mode, obs_source_get_width(source), obs_source_get_height(source));
	}
}

// Same kind: only the settings change. Returns false when the item has no source to update.
bool CaptureStateManager::reuse_capture_item(obs_sceneitem_t *item, obs_data_t *settings)
{
	obs_source_t *source = obs_sceneitem_get_source(item);
	if (!source) {
		return false;
	}
	mark_playtape_managed(source);
	watch_capture_source(source);
	obs_source_update(source, settings);
	return true;
}

bool CaptureStateManager::add_capture_source(obs_scene_t *scene, const NewCaptureSource &spec, AspectRatioMode mode)
{
	obs_source_t *source = obs_source_create(spec.type_id, spec.name.c_str(), spec.settings, nullptr);
	if (!source) {
		Logger::error("Failed to create OBS source '" + std::string(spec.type_id) + "' for '" + spec.name + "'");
		return false;
	}
	mark_playtape_managed(source);
	watch_capture_source(source);

	if (obs_sceneitem_t *item = obs_scene_add(scene, source)) {
		obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM); // capture item goes to the bottom layer
		const SourceSize size = canvas_size();
		apply_aspect_ratio_transform(item, mode, size.width, size.height);
	}
	obs_source_release(source);
	Logger::info("Configured native capture source '" + spec.name + "' (" + spec.type_id + ") in scene '" +
		     spec.scene_name + "'");
	return true;
}

// Foreign capture sources in the scene are reported but never modified or removed (C-03).
static logic::CaptureSourcePlan plan_for_items(const std::vector<CaptureItem> &items, const CaptureTarget &target,
					const std::string &scene_name)
{
	std::vector<logic::CaptureSourceEntry> entries;
	entries.reserve(items.size());
	for (const CaptureItem &candidate : items) {
		entries.push_back(candidate.entry);
	}
	const logic::CaptureSourcePlan plan = logic::plan_capture_source(entries, target.type_id);
	if (plan.foreign_capture_sources > 0) {
		Logger::info("Scene '" + scene_name + "' also contains " + std::to_string(plan.foreign_capture_sources) +
			     " capture source(s) not managed by PlayTape; leaving them untouched.");
	}
	return plan;
}

// Same kind: update the settings of the existing source. Another kind: remove only our own item.
bool CaptureStateManager::reuse_or_remove_item(obs_sceneitem_t *existing, bool same_kind, obs_data_t *settings)
{
	if (!existing) {
		return false;
	}
	if (same_kind) {
		return reuse_capture_item(existing, settings);
	}
	obs_sceneitem_remove(existing);
	return false;
}

bool CaptureStateManager::ensure_capture_source_in_scene(obs_scene_t *scene, const GameProfile &profile,
							 const GameIdentity &identity)
{
	if (!scene || !obs_initialized()) {
		return false;
	}

	const CaptureTarget target = capture_target_for(profile.capture_method);
	const std::string source_name =
		std::string(target.name_prefix) + (profile.game_name.empty() ? identity.exe_name : profile.game_name);
	const std::vector<CaptureItem> items = list_capture_items(scene);
	const logic::CaptureSourcePlan plan = plan_for_items(items, target, profile.scene_name);
	obs_sceneitem_t *existing = plan.managed_index >= 0 ? items[static_cast<size_t>(plan.managed_index)].item : nullptr;

	obs_data_t *settings = capture_settings_for(profile.capture_method, window_string_for(identity));
	const bool same_kind = plan.action == logic::CaptureSourcePlan::Action::Reuse;
	bool ok = reuse_or_remove_item(existing, same_kind, settings);
	if (!ok) {
		ok = add_capture_source(scene, {target.type_id, source_name, profile.scene_name, settings},
					profile.aspect_ratio_mode);
	}
	obs_data_release(settings);
	return ok;
}

void CaptureStateManager::apply_aspect_ratio_transform(obs_sceneitem_t *item, AspectRatioMode mode, uint32_t src_w,
						       uint32_t src_h)
{
	if (!item || mode == AspectRatioMode::Manual) {
		return; // the user has manual control over the transform
	}

	const SourceSize canvas = canvas_size();
	SourceSize size{src_w == 0 ? canvas.width : src_w, src_h == 0 ? canvas.height : src_h};
	size = apply_crop(item, current_profile_, size);

	const logic::FitTransform fit = logic::compute_fit_transform(mode, static_cast<float>(canvas.width),
								     static_cast<float>(canvas.height), size.width,
								     size.height);
	if (!fit.apply) {
		return;
	}

	vec2 pos = {fit.pos_x, fit.pos_y};
	vec2 scale = {fit.scale_x, fit.scale_y};
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
	obs_sceneitem_set_pos(item, &pos);
	obs_sceneitem_set_scale(item, &scale);
	obs_frontend_save();
}

} // namespace playtape::core
