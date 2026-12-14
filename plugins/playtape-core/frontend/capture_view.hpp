#pragma once

// What the capture deck and the Start page show about capturing, filled from the live services by
// the workspace (or by the --ui-tour fixtures). Only values the engine really reports.

#include "playtape/logic/capture_deck.hpp"

#include <QString>

#include <cstdint>
#include <vector>

namespace playtape::frontend {

struct CaptureView {
	logic::DeckKind kind = logic::DeckKind::Off;
	bool buffering = false;          // the replay buffer runs (also under Saving / SaveFailed / LowDisk)
	bool toggle_enabled = true;      // false while the buffer is starting or stopping
	bool recording = false;
	QString recording_time;          // "00:12:47"
	QString recording_size;          // "2,1 GB"
	QString video;                   // "H.264 · 2560×1440 · 60 FPS"
	QString game;                    // empty without an active game
	QString free_space;              // shown with LowDisk
	QString save_hotkey;             // the configured combination, e.g. "Alt+0"
	uint32_t buffer_seconds = 60;
	std::vector<double> mark_ages;   // seconds since each marked moment

	bool operator==(const CaptureView &) const = default;
};

} // namespace playtape::frontend
