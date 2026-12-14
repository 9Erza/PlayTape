#pragma once
// UI-02 / M4-F.2: one injected UI state (the --ui-tour fixtures); replaces a nine-argument call.

#include "../core/capture_state_manager.hpp"
#include "../core/replay_models.hpp"

#include <QString>
#include <cstdint>
#include <vector>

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
	bool auto_replay = true;
	bool save_failed = false;
	QString free_space;      // set = the low disk warning
	QString recording_time;  // set = recording
	QString recording_size;
	QString video;
	QString game_source;
	QString game_icon;
	qint64 session_seconds = 0;
	std::vector<double> mark_ages;
};

} // namespace playtape::frontend
