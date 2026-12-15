#pragma once

// ED-01c: the visible window of the editor timeline. Unzoomed it shows the whole clip; Ctrl+wheel
// zooms around the cursor (the time under the cursor stays put), the wheel scrolls a zoomed view
// and playback pages the view so the playhead stays visible.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace playtape::logic {

struct TimelineView {
	static constexpr int64_t kMinSpanMs = 2000;

	int64_t duration_ms = 0;
	int64_t start_ms = 0;
	int64_t span_ms = 0;

	void reset(int64_t duration)
	{
		duration_ms = std::max<int64_t>(0, duration);
		start_ms = 0;
		span_ms = duration_ms;
	}

	bool zoomed() const { return duration_ms > 0 && span_ms < duration_ms; }
	int64_t end_ms() const { return start_ms + span_ms; }

	// Offset in pixels from the left of a track `width` px wide (outside [0, width] when off-screen).
	double x_of(int64_t ms, int width) const
	{
		if (span_ms <= 0 || width <= 0) return 0.0;
		return static_cast<double>(ms - start_ms) * width / static_cast<double>(span_ms);
	}

	// Time under pixel offset `x`, limited to the visible window and the clip.
	int64_t ms_at(double x, int width) const
	{
		if (span_ms <= 0 || width <= 0) return 0;
		const double cx = std::clamp(x, 0.0, static_cast<double>(width));
		const auto ms = start_ms + static_cast<int64_t>(std::llround(cx * span_ms / width));
		return std::clamp<int64_t>(ms, 0, duration_ms);
	}

	// factor > 1 zooms in. `anchor_ms` keeps its place on screen.
	void zoom_at(int64_t anchor_ms, double factor)
	{
		if (duration_ms <= 0 || factor <= 0.0) return;
		const int64_t min_span = std::min(kMinSpanMs, duration_ms);
		const auto new_span = std::clamp<int64_t>(static_cast<int64_t>(std::llround(span_ms / factor)), min_span, duration_ms);
		const double frac = span_ms > 0 ? static_cast<double>(anchor_ms - start_ms) / static_cast<double>(span_ms) : 0.0;
		start_ms = anchor_ms - static_cast<int64_t>(std::llround(frac * new_span));
		span_ms = new_span;
		clamp();
	}

	// The zoom slider: 0 shows the whole clip, 100 the shortest span; equal steps zoom by equal factors.
	int zoom_level() const
	{
		const int64_t min_span = std::min(kMinSpanMs, duration_ms);
		if (!zoomed() || min_span >= duration_ms) return 0;
		const double range = std::log(static_cast<double>(duration_ms) / static_cast<double>(min_span));
		const double done = std::log(static_cast<double>(duration_ms) / static_cast<double>(span_ms));
		return static_cast<int>(std::lround(100.0 * done / range));
	}

	void set_zoom_level(int level, int64_t anchor_ms)
	{
		const int64_t min_span = std::min(kMinSpanMs, duration_ms);
		if (min_span <= 0 || span_ms <= 0) return;
		const double range = static_cast<double>(duration_ms) / static_cast<double>(min_span);
		const double span = duration_ms / std::pow(range, std::clamp(level, 0, 100) / 100.0);
		zoom_at(anchor_ms, static_cast<double>(span_ms) / span);
	}

	void scroll_by(int64_t delta_ms)
	{
		start_ms += delta_ms;
		clamp();
	}

	// Pages the view when `ms` left it, putting `ms` a tenth of the way in.
	void ensure_visible(int64_t ms)
	{
		if (!zoomed() || (ms >= start_ms && ms <= end_ms())) return;
		start_ms = ms - span_ms / 10;
		clamp();
	}

	void clamp()
	{
		span_ms = std::clamp<int64_t>(span_ms, 0, duration_ms);
		start_ms = std::clamp<int64_t>(start_ms, 0, duration_ms - span_ms);
	}
};

// Ruler tick spacing: the smallest "nice" step that keeps labels at least `min_px` apart.
inline int64_t ruler_step_ms(int64_t span_ms, int width_px, int min_px = 70)
{
	static constexpr int64_t kSteps[] = {1000, 2000, 5000, 10000, 15000, 30000, 60000, 120000, 300000, 600000, 1800000};
	if (span_ms <= 0 || width_px <= 0) return kSteps[0];
	for (int64_t step : kSteps) {
		if (static_cast<double>(step) * width_px / static_cast<double>(span_ms) >= min_px) return step;
	}
	return kSteps[std::size(kSteps) - 1];
}

} // namespace playtape::logic
