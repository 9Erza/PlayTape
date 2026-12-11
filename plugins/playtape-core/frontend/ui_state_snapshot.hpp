#pragma once
// UI-02 / M4-F.2: one injected UI state (the --ui-tour fixtures); replaces a nine-argument call.

#include "../core/capture_state_manager.hpp"
#include "../core/replay_models.hpp"

#include <QString>
#include <cstdint>

namespace playtape::frontend {

struct UiStateSnapshot {
	bool active_game = false;
	QString game_title;
	QString game_exe;
	uint32_t pid = 0;
	QString duration;
	QString profile_name;
	core::CaptureState capture_state = core::CaptureState::NotDetected;
	QString capture_details;
	ReplayState replay_state = ReplayState::Idle;
};

} // namespace playtape::frontend
