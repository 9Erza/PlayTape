#include "playtape/logic/obs_video_settings.hpp"

#include <cmath>
#include <cstdlib>

namespace playtape::logic {

uint32_t obs_fps_from_config(int fps_type, const std::string &fps_common, uint32_t fps_int, uint32_t fps_num,
			     uint32_t fps_den)
{
	switch (fps_type) {
	case 1:
		return fps_int;
	case 2:
		if (fps_den == 0) {
			return 0;
		}
		return static_cast<uint32_t>(std::lround(static_cast<double>(fps_num) / static_cast<double>(fps_den)));
	case 0:
	default: {
		if (fps_common.empty()) {
			return 0;
		}
		char *end = nullptr;
		const double v = std::strtod(fps_common.c_str(), &end);
		if (end == fps_common.c_str() || v <= 0.0) {
			return 0;
		}
		return static_cast<uint32_t>(std::lround(v));
	}
	}
}

} // namespace playtape::logic
