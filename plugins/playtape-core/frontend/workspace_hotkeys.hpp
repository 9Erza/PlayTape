#pragma once

// A-02b: OBS frontend hotkeys of the PlayTape workspace (tab navigation, preview, mixer, next source,
// clip editor; demo hotkeys only with PLAYTAPE_DEV_TOOLS). Moved out of playtape_workspace.cpp.
// The callbacks run on the OBS hotkey thread and only queue work to PlayTapeWorkspace::instance().

namespace playtape::frontend {

// Registers the hotkeys once; later calls do nothing until unregister_workspace_hotkeys().
void register_workspace_hotkeys();
void unregister_workspace_hotkeys();

} // namespace playtape::frontend
