#pragma once

#include <string>
#include <cstdint>

namespace playtape::core {

struct GameProfile {
	std::string profile_id;       // e.g. "default", "steam:730", "epic:Fortnite", "exe:cs2.exe"
	std::string game_name;        // Display name: "Counter-Strike 2"
	std::string exe_name;         // Executable name: "cs2.exe"
	std::string scene_name;       // Assigned OBS scene name: "PlayTape - Counter-Strike 2"
	uint32_t replay_seconds = 60; // 0 = inherit global config
	std::string notes;
	int64_t created_at = 0;       // Epoch timestamp seconds
	int64_t updated_at = 0;       // Epoch timestamp seconds
};

} // namespace playtape::core
