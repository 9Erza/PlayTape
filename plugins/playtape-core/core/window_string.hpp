#pragma once

// C-02 helpers now live in the platform-independent logic library (T-02).
#include "playtape/logic/window_string.hpp"

namespace playtape::core {
using logic::encode_obs_window_field;
using logic::format_obs_window_string;
using logic::replace_all_in_place;
} // namespace playtape::core
