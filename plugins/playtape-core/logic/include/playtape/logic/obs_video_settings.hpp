#pragma once

// R-09: read OBS video settings ([Video] in basic.ini) into plain values. Pure logic.

#include <cstdint>
#include <string>

namespace playtape::logic {

// OBS stores FPS in one of three forms, selected by [Video] FPSType:
// 0 = common string (FPSCommon, e.g. "60" or "29.97"), 1 = integer (FPSInt), 2 = fraction (FPSNum/FPSDen).
// Returns the rounded integer FPS, or 0 when the values are unusable.
uint32_t obs_fps_from_config(int fps_type, const std::string &fps_common, uint32_t fps_int, uint32_t fps_num,
			     uint32_t fps_den);

} // namespace playtape::logic
