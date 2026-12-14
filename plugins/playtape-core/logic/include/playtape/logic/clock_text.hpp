#pragma once

// A position or length inside a clip, as the player and the editor show it: "0:12,4", "1:02:03".

#include <algorithm>
#include <cstdint>
#include <string>

namespace playtape::logic {

inline std::string format_clock(int64_t ms, int decimals, char decimal_point)
{
	const int64_t safe = std::max<int64_t>(0, ms);
	const int64_t total = safe / 1000;
	const auto two = [](int64_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
	std::string text = total < 3600 ? std::to_string(total / 60)
					: std::to_string(total / 3600) + ':' + two(total / 60 % 60);
	text += ':' + two(total % 60);
	if (decimals > 0) {
		const std::string thousandths = std::to_string(1000 + safe % 1000).substr(1);
		text += decimal_point + thousandths.substr(0, static_cast<size_t>(decimals));
	}
	return text;
}

} // namespace playtape::logic
