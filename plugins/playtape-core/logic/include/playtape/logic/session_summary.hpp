#pragma once

// S-01: end-of-session summary ("CS2 · 1 h 12 min · 4 clips (180 MB)") helpers. Pure logic.

#include <cstdint>
#include <string>

namespace playtape::logic {

// Polish plural categories (also used to pick EN keys: One vs the rest).
enum class PluralForm { One, Few, Many };

inline PluralForm polish_plural(int64_t n)
{
	if (n == 1) {
		return PluralForm::One;
	}
	const int64_t mod10 = n % 10;
	const int64_t mod100 = n % 100;
	if (mod10 >= 2 && mod10 <= 4 && !(mod100 >= 12 && mod100 <= 14)) {
		return PluralForm::Few;
	}
	return PluralForm::Many;
}

// "45 s", "12 min", "1 h 12 min" (hours drop seconds, minutes drop seconds).
inline std::string format_session_length(int64_t seconds)
{
	if (seconds < 0) {
		seconds = 0;
	}
	if (seconds < 60) {
		return std::to_string(seconds) + " s";
	}
	const int64_t hours = seconds / 3600;
	const int64_t minutes = (seconds % 3600) / 60;
	if (hours == 0) {
		return std::to_string(minutes) + " min";
	}
	return std::to_string(hours) + " h " + std::to_string(minutes) + " min";
}

// "180 MB" below 1 GB, "1.4 GB" above.
inline std::string format_size_short(uint64_t bytes)
{
	const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
	if (mb < 1024.0) {
		return std::to_string(static_cast<int64_t>(mb + 0.5)) + " MB";
	}
	const double gb = mb / 1024.0;
	const int64_t tenths = static_cast<int64_t>(gb * 10.0 + 0.5);
	return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " GB";
}

} // namespace playtape::logic
