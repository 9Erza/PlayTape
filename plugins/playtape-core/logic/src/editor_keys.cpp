#include "playtape/logic/editor_keys.hpp"

namespace playtape::logic {

namespace {

EditorKeyResult act(EditorAction action)
{
	EditorKeyResult result;
	result.handled = true;
	result.action = action;
	return result;
}

EditorKeyResult seek(StepSize step, int direction, bool pause_first = false)
{
	EditorKeyResult result = act(EditorAction::SeekStep);
	result.step = step;
	result.direction = direction;
	result.pause_first = pause_first;
	return result;
}

// Handled and nothing to do (the key belongs to the editor but does not apply right now).
EditorKeyResult swallow()
{
	EditorKeyResult result;
	result.handled = true;
	return result;
}

// Keys whose meaning does not depend on the editor state; `found` tells whether `key` is one of them.
EditorKeyResult fixed_binding(EditorKey key, bool &found)
{
	found = true;
	switch (key) {
	case EditorKey::Space:
		return act(EditorAction::TogglePlay);
	case EditorKey::MarkIn:
		return act(EditorAction::MarkIn);
	case EditorKey::MarkOut:
		return act(EditorAction::MarkOut);
	case EditorKey::Back5:
		return seek(StepSize::FiveSeconds, -1);
	case EditorKey::Home:
		return act(EditorAction::JumpIn);
	case EditorKey::End:
		return act(EditorAction::JumpOut);
	default:
		found = false;
		return {};
	}
}

bool is_arrow(EditorKey key)
{
	return key == EditorKey::Left || key == EditorKey::Right;
}

bool is_playback_key(EditorKey key)
{
	return key == EditorKey::Pause || key == EditorKey::Play;
}

bool is_frame_key(EditorKey key)
{
	return key == EditorKey::FramePrev || key == EditorKey::FrameNext;
}

int direction_of(EditorKey key)
{
	const bool backwards = key == EditorKey::Left || key == EditorKey::FramePrev;
	return backwards ? -1 : 1;
}

// K pauses only while playing and L plays only while paused; otherwise the key is swallowed.
EditorKeyResult playback_binding(EditorKey key, bool playing)
{
	const bool changes_state = (key == EditorKey::Pause) == playing;
	return changes_state ? act(EditorAction::TogglePlay) : swallow();
}

EditorKeyResult state_binding(EditorKey key, const EditorKeyState &state)
{
	const int direction = direction_of(key);
	if (is_arrow(key)) return seek(state.shift ? StepSize::FiveSeconds : StepSize::Second, direction);
	if (is_playback_key(key)) return playback_binding(key, state.playing);
	if (is_frame_key(key)) return seek(StepSize::Frame, direction, state.playing);
	if (key == EditorKey::Export && state.ctrl) return act(EditorAction::Export);
	return {};
}

} // namespace

EditorKeyResult resolve_editor_key(EditorKey key, const EditorKeyState &state)
{
	if (key == EditorKey::Escape) return act(state.exporting ? EditorAction::CancelExport : EditorAction::Close);
	if (!state.has_clip) return {};

	bool found = false;
	const EditorKeyResult fixed = fixed_binding(key, found);
	return found ? fixed : state_binding(key, state);
}

} // namespace playtape::logic
