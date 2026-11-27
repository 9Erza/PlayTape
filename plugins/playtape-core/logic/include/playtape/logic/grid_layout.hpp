#pragma once

// L-08a: how many fixed-width cards fit in a row and how far apart they are, so the clip grid
// uses the whole width instead of leaving an empty strip on the right.

#include <algorithm>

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

} // namespace playtape::logic
