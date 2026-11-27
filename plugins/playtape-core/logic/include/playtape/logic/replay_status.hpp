#pragma once

// UX-09: one source of truth for the replay buffer status shown in the header and the Games view.

namespace playtape::logic {

enum class ReplayStatusKind {
	WaitingForGame, // auto-replay on, buffer not running yet: it starts with the next game
	Buffering,      // buffer running: the save hotkey stores the last N seconds
	Saving,         // a clip is being written
	Off,            // buffer not running and auto-replay off: the user must start it
};

inline ReplayStatusKind replay_status_kind(bool buffering, bool saving, bool auto_replay)
{
	if (saving) {
		return ReplayStatusKind::Saving;
	}
	if (buffering) {
		return ReplayStatusKind::Buffering;
	}
	return auto_replay ? ReplayStatusKind::WaitingForGame : ReplayStatusKind::Off;
}

} // namespace playtape::logic
