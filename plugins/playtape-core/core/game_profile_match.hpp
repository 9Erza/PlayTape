#pragma once

// QA-15a: which stored profile belongs to a detected game, and what a new one looks like.

#include "game_identity.hpp"
#include "game_profile_storage.hpp"

#include <optional>
#include <string>

namespace playtape::core {

// The profile whose executable name and install folder both match (protects against path hash collisions).
std::optional<std::string> profile_in_same_folder(const ProfileMap &profiles, const GameIdentity &identity);

// The single profile using this executable name; none when several games share it (e.g. game.exe).
std::optional<std::string> only_profile_with_exe(const ProfileMap &profiles, const GameIdentity &identity);

enum class ExeMatch {
	Moved,     // the old folder is gone and the game now runs from a new one
	Same,      // installs cannot be told apart, keep using the profile
	OtherGame, // both folders are real: another game with the same executable name
};

ExeMatch classify_exe_match(const GameProfile &existing, const GameIdentity &identity);

std::string install_dir_of(const GameIdentity &identity);

GameProfile new_game_profile(const GameIdentity &identity, const std::string &profile_id, int64_t now);
GameProfile default_game_profile(int64_t now);

} // namespace playtape::core
