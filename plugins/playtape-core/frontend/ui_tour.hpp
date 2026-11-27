#pragma once

// T-06: `PlayTape.exe --portable --ui-tour <folder>` switches through every main view and settings
// page at 1280x720 and 1920x1080, saves a PNG of the window for each one and then exits cleanly.
// Lets agents (and humans) review the UI without driving the mouse or keyboard.

#include <QString>

class QMainWindow;

namespace playtape::frontend {

class PlayTapeWorkspace;

void run_ui_tour(PlayTapeWorkspace *workspace, QMainWindow *main_window, const QString &out_dir);

} // namespace playtape::frontend
