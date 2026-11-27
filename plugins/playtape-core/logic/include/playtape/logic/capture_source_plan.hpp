#pragma once

// C-03: decide which scene item CaptureStateManager may touch. PlayTape only manages
// sources it created (private settings flag `playtape_managed`); user sources are
// reported but never modified or removed.

#include <string>
#include <string_view>
#include <vector>

namespace playtape::logic {

struct CaptureSourceEntry {
	std::string source_id; // OBS source id: game_capture / window_capture / monitor_capture
	bool managed = false;  // created by PlayTape
};

struct CaptureSourcePlan {
	enum class Action {
		Create,  // no PlayTape source in the scene
		Reuse,   // PlayTape source of the right kind: update settings
		Replace  // PlayTape source of another kind: remove it, then create
	};

	Action action = Action::Create;
	int managed_index = -1;         // index into the input vector, -1 when none
	int foreign_capture_sources = 0; // capture sources PlayTape must leave alone
};

bool is_capture_source_id(std::string_view source_id);
CaptureSourcePlan plan_capture_source(const std::vector<CaptureSourceEntry> &items, std::string_view target_id);

} // namespace playtape::logic
