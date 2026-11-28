#pragma once

// L-08a: how many fixed-width cards fit in a row and how far apart they are, so the clip grid
// uses the whole width instead of leaving an empty strip on the right.

#include <algorithm>
#include <cstdint>

namespace playtape::logic {

struct GridFit {
	int columns = 1;
	int spacing = 0; // horizontal gap between cards
};

inline GridFit fit_grid(int available_width, int item_width, int min_spacing, int max_spacing)
{
	GridFit fit;
	fit.spacing = min_spacing;
	if (item_width <= 0 || available_width <= item_width) {
		return fit;
	}
	fit.columns = std::max(1, (available_width + min_spacing) / (item_width + min_spacing));
	if (fit.columns > 1) {
		const int free_space = available_width - fit.columns * item_width;
		fit.spacing = std::clamp(free_space / (fit.columns - 1), min_spacing, max_spacing);
	}
	return fit;
}

// L-08b: section of the clip library for a clip saved `days_ago` calendar days before today.
enum class DateGroup { Today = 0, Yesterday = 1, LastWeek = 2, LastMonth = 3, Older = 4 };

inline DateGroup date_group_for_days_ago(int64_t days_ago)
{
	if (days_ago <= 0) {
		return DateGroup::Today; // also clock skew / future timestamps
	}
	if (days_ago == 1) {
		return DateGroup::Yesterday;
	}
	if (days_ago < 7) {
		return DateGroup::LastWeek;
	}
	if (days_ago < 31) {
		return DateGroup::LastMonth;
	}
	return DateGroup::Older;
}

} // namespace playtape::logic
