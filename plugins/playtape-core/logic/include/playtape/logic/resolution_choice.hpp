#pragma once

// QA-09b: how the recording page labels and selects an output resolution. Pure C++.

#include <cstdint>
#include <utility>
#include <vector>

namespace playtape::logic {

enum class ResolutionTag { None, Native, Hd720, FullHd, Qhd, Uhd };

// Label for a resolution offered for a display of the given native size.
ResolutionTag resolution_tag(uint32_t width, uint32_t height, uint32_t native_width, uint32_t native_height);

// After the list of resolutions was rebuilt for another display: the index of `previous` when it should
// stay selected (the user picked a non-native size and the list still has it), otherwise 0 = native.
int resolution_index_to_keep(const std::vector<std::pair<uint32_t, uint32_t>> &list, std::pair<int, int> previous,
			     std::pair<uint32_t, uint32_t> native);

// Encoders need even dimensions.
inline bool has_odd_dimension(int width, int height)
{
	return width % 2 != 0 || height % 2 != 0;
}

} // namespace playtape::logic
