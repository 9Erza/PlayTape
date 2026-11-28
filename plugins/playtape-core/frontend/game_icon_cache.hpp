#pragma once

// L-08c: game icons for the clip library. The icon is taken from the game's .exe the first time a
// clip is saved in that game and cached as a small PNG next to the thumbnails, so the library can
// show it later without the game running.

#include <QString>

namespace playtape::frontend {

// Stores the exe icon for `game_name` if it is not cached yet (main thread).
void remember_game_icon(const QString &game_name, const QString &exe_path);

// Path of the cached PNG, or empty when there is none.
QString game_icon_path(const QString &game_name);

} // namespace playtape::frontend
