#pragma once

// SC-08: Dota 2 Game State Integration. The payload comes from the same local GSI server as CS2
// (provider.appid tells the games apart); Dota2EventTracker turns the cumulative player counters
// into kill / multi-kill / death highlights.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace playtape::logic {

inline constexpr int kDota2AppId = 570;

struct Dota2GsiPayload {
	std::string auth_token; // auth.token
	int appid = 0;          // provider.appid
	std::string match_id;   // map.matchid
	std::string game_state; // map.game_state, e.g. "DOTA_GAMERULES_STATE_GAME_IN_PROGRESS"
	int clock_time = 0;     // map.clock_time (seconds, negative before the horn)
	int kills = -1;         // player.kills, -1 when there is no player block (menu, spectating)
	int deaths = -1;        // player.deaths
	int kill_streak = 0;    // player.kill_streak
};

// false when json is not a JSON object; missing or mistyped fields keep their defaults.
// Authentication is the caller's job.
bool parse_dota2_gsi(std::string_view json, Dota2GsiPayload &out);

// provider.appid of any Valve GSI payload (0 when missing or not a JSON object).
int gsi_provider_appid(std::string_view json);

struct Dota2Highlight {
	enum class Kind { Kill, MultiKill, Death };
	Kind kind = Kind::Kill;
	int multi_kill = 1;  // kills inside the multi-kill window, 1 for a single kill
	std::string subtype; // "SingleKill", "DoubleKill", "TripleKill", "UltraKill", "Rampage", "Death"
	int kills = 0;       // player totals after the change
	int deaths = 0;
};

class Dota2EventTracker {
public:
	// Dota 2 counts a multi-kill when the next kill follows within about 18 seconds.
	static constexpr int64_t kMultiKillWindowMs = 18000;

	// Returns at most one kill highlight and one death highlight per payload. The first payload
	// of a match (or after the counters went down) only sets the baseline, so starting PlayTape
	// in the middle of a game does not clip old kills.
	std::vector<Dota2Highlight> update(const Dota2GsiPayload &payload, int64_t now_ms);
	void reset();

	static std::string multi_kill_subtype(int multi_kill);

private:
	bool has_baseline_ = false;
	std::string match_id_;
	int kills_ = 0;
	int deaths_ = 0;
	int multi_ = 0;
	int64_t last_kill_ms_ = 0;
};

} // namespace playtape::logic
