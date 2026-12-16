#pragma once

#include <filesystem>

namespace playtape::core {

// True for --portable/-p or a portable marker file next to bin/.
bool portable_launch();

// PlayTape's own folder: <root>/config/PlayTape when portable, else %APPDATA%/PlayTape.
std::filesystem::path app_data_dir();

} // namespace playtape::core
