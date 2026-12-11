#pragma once

// QA-12a: what a key press does in the clip editor. Pure C++ (no Qt): the widget maps its key codes to
// EditorKey and performs the returned action.

namespace playtape::logic {

enum class EditorKey {
	Other,
	Space,
	MarkIn,
	MarkOut,
	Left,
	Right,
	Back5,
	Pause,
	Play,
	FramePrev,
	FrameNext,
	Home,
	End,
	Export,
	Escape
};

struct EditorKeyState {
	bool has_clip = false;
	bool shift = false;
	bool ctrl = false;
	bool playing = false;
	bool exporting = false;
};

enum class EditorAction { None, TogglePlay, MarkIn, MarkOut, SeekStep, JumpIn, JumpOut, Export, CancelExport, Close };
enum class StepSize { None, Second, FiveSeconds, Frame };

struct EditorKeyResult {
	bool handled = false; // false: leave the event to the base widget
	EditorAction action = EditorAction::None;
	StepSize step = StepSize::None; // for SeekStep
	int direction = 0;              // -1 back, +1 forward
	bool pause_first = false;       // frame steps only make sense while paused
};

EditorKeyResult resolve_editor_key(EditorKey key, const EditorKeyState &state);

} // namespace playtape::logic
