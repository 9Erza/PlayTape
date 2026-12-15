#pragma once

// A++ shell: the pure decisions behind the bottom capture deck and the Start page.
// No OBS, Qt or Win32; the widgets only paint what these functions return.

#include <algorithm>
#include <array>
#include <vector>

namespace playtape::logic {

enum class DeckKind {
	Buffering,  // the replay buffer runs: the save action stores the last N seconds
	Waiting,    // auto-replay on, the buffer starts with the next game
	Off,        // no buffer and no auto-replay: the user has to start it
	Saving,     // a clip is being written
	SaveFailed, // the last save did not produce a file, the buffer still runs
	LowDisk,    // the recording drive is below the warning threshold
};

struct DeckInputs {
	bool buffering = false;
	bool saving = false;
	bool save_failed = false;
	bool auto_replay = false;
	bool low_disk = false;
};

// Recording is not a kind: it runs next to any of these and only changes the headline.
inline DeckKind deck_kind(const DeckInputs &in)
{
	if (in.saving) {
		return DeckKind::Saving;
	}
	if (in.low_disk) {
		return DeckKind::LowDisk;
	}
	if (in.buffering) {
		return in.save_failed ? DeckKind::SaveFailed : DeckKind::Buffering;
	}
	return in.auto_replay ? DeckKind::Waiting : DeckKind::Off;
}

// The 88 px deck with the tape needs a wide window; tool pages keep the 52 px one.
inline constexpr int kFullDeckMinWidth = 1360;

inline bool deck_is_compact(int window_width, bool page_allows_full)
{
	return !page_allows_full || window_width < kFullDeckMinWidth;
}

// Ages of the four labels left of "now": -N, -3N/4, -N/2, -N/4.
inline std::array<int, 4> tape_tick_seconds(int window_sec)
{
	return {window_sec, window_sec * 3 / 4, window_sec / 2, window_sec / 4};
}

// Marks as fractions of the tape, 0 = the oldest buffered second, 1 = now. Older marks are dropped.
inline std::vector<double> tape_mark_positions(const std::vector<double> &ages_sec, double window_sec)
{
	std::vector<double> out;
	if (window_sec <= 0.0) {
		return out;
	}
	for (const double age : ages_sec) {
		if (age >= 0.0 && age <= window_sec) {
			out.push_back(1.0 - age / window_sec);
		}
	}
	return out;
}

// Start page: session panel beside the hero, hidden in narrow windows.
inline int session_panel_width(int window_width)
{
	if (window_width < 1180) {
		return 0;
	}
	if (window_width < 1440) {
		return 324;
	}
	return window_width < 1920 ? 424 : 440;
}

// One row of recent clips: cards at least 210 px wide with 16 px gaps, six at most.
inline int recent_clip_columns(int content_width)
{
	return std::clamp((content_width + 16) / 226, 1, 6);
}

} // namespace playtape::logic
