#include "obs_profile_migration.hpp"

#include <cstdint>
#include <cstring>

namespace playtape::core {

bool migrate_obs_profile_defaults_v1(config_t *cfg)
{
	if (!cfg) {
		return false;
	}

	bool changed = false;

	// Pre-PlayTape profiles used the stream encoder for recordings (720p x264).
	const char *quality = config_get_string(cfg, "SimpleOutput", "RecQuality");
	if (!quality || std::strcmp(quality, "Stream") == 0) {
		config_set_string(cfg, "SimpleOutput", "RecQuality", "HQ");
		changed = true;
	}

	// Output scaled below the canvas (OBS default 1280x720 on a 1080p+ canvas).
	const auto base_cx = static_cast<uint32_t>(config_get_uint(cfg, "Video", "BaseCX"));
	const auto base_cy = static_cast<uint32_t>(config_get_uint(cfg, "Video", "BaseCY"));
	const auto out_cx = static_cast<uint32_t>(config_get_uint(cfg, "Video", "OutputCX"));
	if (out_cx < 1920 && base_cx >= 1920) {
		config_set_uint(cfg, "Video", "OutputCX", base_cx);
		config_set_uint(cfg, "Video", "OutputCY", base_cy);
		changed = true;
	}

	// OBS default 30 FPS -> 60 FPS for gameplay.
	const auto fps_num = static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSNum"));
	if (fps_num < 60) {
		config_set_uint(cfg, "Video", "FPSCommon", 60);
		config_set_uint(cfg, "Video", "FPSNum", 60);
		config_set_uint(cfg, "Video", "FPSDen", 1);
		changed = true;
	}

	return changed;
}

} // namespace playtape::core
