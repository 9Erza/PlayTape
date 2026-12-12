#pragma once

// QA-15a: profiles.json reading and writing. No manager state: the caller owns the map and the lock.

#include "game_profile.hpp"

#include <string>
#include <unordered_map>

namespace playtape::core {

using ProfileMap = std::unordered_map<std::string, GameProfile>;

struct StoredProfiles {
	ProfileMap profiles;
	std::string active_id;
	bool migrated = false; // a legacy profile was renamed, so the file should be written again
};

// Falls back to the temporary copy left by an interrupted save.
StoredProfiles read_profiles(const std::string &path);
bool write_profiles(const std::string &path, const std::string &active_id, const ProfileMap &profiles);

} // namespace playtape::core
