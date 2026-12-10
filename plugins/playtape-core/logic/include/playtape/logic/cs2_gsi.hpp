#pragma once

// T-09: the fields PlayTape reads from a CS2 Game State Integration payload.

#include <string>
#include <string_view>

namespace playtape::logic {

struct Cs2GsiPayload {
	std::string auth_token;  // auth.token
	int map_round = -1;      // map.round
	std::string round_phase; // round.phase, or map.phase when that is missing
	int round_kills = 0;     // player.state.round_kills
	int round_killhs = 0;    // player.state.round_killhs
	int mvps = 0;            // player.match_stats.mvps
};

// false when json is not a JSON object; missing or mistyped fields keep their defaults.
// Authentication is the caller's job.
bool parse_cs2_gsi(std::string_view json, Cs2GsiPayload &out);

} // namespace playtape::logic
