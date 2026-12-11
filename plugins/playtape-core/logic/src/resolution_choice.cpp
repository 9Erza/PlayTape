#include "playtape/logic/resolution_choice.hpp"

#include <algorithm>

namespace playtape::logic {

ResolutionTag resolution_tag(uint32_t width, uint32_t height, uint32_t native_width, uint32_t native_height)
{
	if (width == native_width && height == native_height) return ResolutionTag::Native;
	static const std::pair<uint32_t, ResolutionTag> tiers[] = {{720, ResolutionTag::Hd720},
								   {1080, ResolutionTag::FullHd},
								   {1440, ResolutionTag::Qhd},
								   {2160, ResolutionTag::Uhd}};
	for (const auto &tier : tiers) {
		if (tier.first == height) return tier.second;
	}
	return ResolutionTag::None;
}

int resolution_index_to_keep(const std::vector<std::pair<uint32_t, uint32_t>> &list, std::pair<int, int> previous,
			     std::pair<uint32_t, uint32_t> native)
{
	if (previous.first <= 0 || previous.second <= 0) return 0;
	const std::pair<uint32_t, uint32_t> wanted(static_cast<uint32_t>(previous.first),
						   static_cast<uint32_t>(previous.second));
	if (wanted == native) return 0; // AUTO: follow the native resolution
	const auto it = std::find(list.begin(), list.end(), wanted);
	return it == list.end() ? 0 : static_cast<int>(it - list.begin());
}

} // namespace playtape::logic
