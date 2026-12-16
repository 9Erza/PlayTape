#pragma once

// Pure decisions behind CaptureStateManager::tick (C-04, N-02): how long a capture source may
// deliver no frames, when to re-fit the source to the canvas, when to tell the user the
// capture was lost. No OBS, no Qt - unit-tested in logic/tests.

#include <cstdint>

namespace playtape::logic {

// ~3 s of frameless 500 ms ticks before the UI reports a problem.
constexpr int kFramelessGraceTicks = 6;
// N-02: at most one "capture lost" notification per minute.
constexpr int64_t kCaptureLostDebounceSec = 60;

struct AutoFitInput {
	bool manual_aspect = false;    // the user owns the transform
	bool auto_fit_enabled = false; // profile setting
	bool was_hooked = false;       // the source was already fitted at this size
	uint32_t last_width = 0;
	uint32_t last_height = 0;
	uint32_t width = 0;
	uint32_t height = 0;
};

// P0-2 B: fit on the first hook and whenever the game's size changes.
bool needs_auto_fit(const AutoFitInput &input);

// N-02: true when a capture failure should raise a notification now.
bool capture_lost_notice_due(int64_t now_sec, int64_t last_notice_sec);

} // namespace playtape::logic
