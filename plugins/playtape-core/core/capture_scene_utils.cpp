#include "capture_scene_utils.hpp"

#include <obs-frontend-api.h>

#include <cstring>

namespace playtape::core {

namespace {

// C-03: the private settings flag covers the current session; the name prefixes are the persisted
// marker (OBS does not save private settings in the scene collection) and also adopt sources from
// older versions.
constexpr const char *kManagedPrivateKey = "playtape_managed";

bool has_managed_flag(obs_source_t *source)
{
	obs_data_t *priv = obs_source_get_private_settings(source);
	if (!priv) {
		return false;
	}
	const bool managed = obs_data_get_bool(priv, kManagedPrivateKey);
	obs_data_release(priv);
	return managed;
}

bool has_managed_name_prefix(const char *name)
{
	if (!name) {
		return false;
	}
	for (const char *prefix : {"Gra: ", "Okno: ", "Ekran: "}) {
		if (strncmp(name, prefix, strlen(prefix)) == 0) {
			return true;
		}
	}
	return false;
}

obs_source_t *open_scene_source(const std::string &scene_name, bool fallback_to_current)
{
	if (!scene_name.empty()) {
		if (obs_source_t *source = obs_get_source_by_name(scene_name.c_str())) {
			return source;
		}
	}
	return fallback_to_current ? obs_frontend_get_current_scene() : nullptr;
}

} // namespace

bool is_playtape_managed_source(obs_source_t *source)
{
	if (!source) {
		return false;
	}
	return has_managed_flag(source) || has_managed_name_prefix(obs_source_get_name(source));
}

void mark_playtape_managed(obs_source_t *source)
{
	if (!source) {
		return;
	}
	obs_data_t *priv = obs_source_get_private_settings(source);
	if (priv) {
		obs_data_set_bool(priv, kManagedPrivateKey, true);
		obs_data_release(priv);
	}
}

ProfileScene::ProfileScene(const std::string &scene_name, bool fallback_to_current)
	: source_(open_scene_source(scene_name, fallback_to_current)),
	  scene_(source_ ? obs_scene_from_source(source_) : nullptr)
{
}

ProfileScene::~ProfileScene()
{
	if (source_) {
		obs_source_release(source_);
	}
}

std::vector<CaptureItem> list_capture_items(obs_scene_t *scene)
{
	std::vector<CaptureItem> items;
	obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
		obs_source_t *source = obs_sceneitem_get_source(item);
		const char *id = source ? obs_source_get_id(source) : nullptr;
		if (id && logic::is_capture_source_id(id)) {
			static_cast<std::vector<CaptureItem> *>(param)->push_back({item, {id, is_playtape_managed_source(source)}});
		}
		return true;
	}, &items);
	return items;
}

obs_sceneitem_t *find_managed_capture_item(obs_scene_t *scene)
{
	for (const CaptureItem &candidate : list_capture_items(scene)) {
		if (candidate.entry.managed) {
			return candidate.item;
		}
	}
	return nullptr;
}

} // namespace playtape::core
