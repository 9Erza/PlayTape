#include "playtape/logic/dota2_gsi.hpp"

#include "playtape/logic/json_value.hpp"

namespace playtape::logic {

bool parse_dota2_gsi(std::string_view json, Dota2GsiPayload &out)
{
	const auto root = JsonValue::parse(json);
	if (!root || !root->is_object()) {
		return false;
	}
	const JsonValue &map = (*root)["map"];
	const JsonValue &player = (*root)["player"];

	Dota2GsiPayload payload;
	payload.auth_token = (*root)["auth"]["token"].as_string();
	payload.appid = (*root)["provider"]["appid"].as_int(0);
	payload.match_id = map["matchid"].as_string();
	payload.game_state = map["game_state"].as_string();
	payload.clock_time = map["clock_time"].as_int(0);
	if (player.is_object()) {
		payload.kills = player["kills"].as_int(-1);
		payload.deaths = player["deaths"].as_int(-1);
		payload.kill_streak = player["kill_streak"].as_int(0);
	}
	out = payload;
	return true;
}

int gsi_provider_appid(std::string_view json)
{
	const auto root = JsonValue::parse(json);
	if (!root || !root->is_object()) {
		return 0;
	}
	return (*root)["provider"]["appid"].as_int(0);
}

std::string Dota2EventTracker::multi_kill_subtype(int multi_kill)
{
	switch (multi_kill) {
	case 1: return "SingleKill";
	case 2: return "DoubleKill";
	case 3: return "TripleKill";
	case 4: return "UltraKill";
	default: return multi_kill >= 5 ? "Rampage" : "SingleKill";
	}
}

void Dota2EventTracker::reset()
{
	*this = Dota2EventTracker{};
}

std::vector<Dota2Highlight> Dota2EventTracker::update(const Dota2GsiPayload &payload, int64_t now_ms)
{
	std::vector<Dota2Highlight> out;
	if (payload.kills < 0 || payload.deaths < 0) {
		return out; // no player block: menu, hero selection without data, spectating
	}
	const bool new_match = !payload.match_id.empty() && payload.match_id != match_id_;
	if (!has_baseline_ || new_match || payload.kills < kills_ || payload.deaths < deaths_) {
		has_baseline_ = true;
		match_id_ = payload.match_id.empty() ? match_id_ : payload.match_id;
		kills_ = payload.kills;
		deaths_ = payload.deaths;
		multi_ = 0;
		last_kill_ms_ = 0;
		return out;
	}

	if (payload.kills > kills_) {
		const int added = payload.kills - kills_;
		const bool chained = multi_ > 0 && now_ms - last_kill_ms_ <= kMultiKillWindowMs;
		multi_ = (chained ? multi_ : 0) + added;
		last_kill_ms_ = now_ms;
		Dota2Highlight kill;
		kill.kind = multi_ > 1 ? Dota2Highlight::Kind::MultiKill : Dota2Highlight::Kind::Kill;
		kill.multi_kill = multi_;
		kill.subtype = multi_kill_subtype(multi_);
		kill.kills = payload.kills;
		kill.deaths = payload.deaths;
		out.push_back(kill);
	}
	if (payload.deaths > deaths_) {
		Dota2Highlight death;
		death.kind = Dota2Highlight::Kind::Death;
		death.subtype = "Death";
		death.kills = payload.kills;
		death.deaths = payload.deaths;
		out.push_back(death);
	}
	kills_ = payload.kills;
	deaths_ = payload.deaths;
	return out;
}

} // namespace playtape::logic
