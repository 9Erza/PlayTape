#include "playtape/logic/cs2_gsi.hpp"

#include "playtape/logic/json_value.hpp"

namespace playtape::logic {

bool parse_cs2_gsi(std::string_view json, Cs2GsiPayload &out)
{
	const auto root = JsonValue::parse(json);
	if (!root || !root->is_object()) {
		return false;
	}
	const JsonValue &map = (*root)["map"];
	const JsonValue &player = (*root)["player"];
	const JsonValue &state = player["state"];

	Cs2GsiPayload payload;
	payload.auth_token = (*root)["auth"]["token"].as_string();
	payload.map_round = map["round"].as_int(-1);
	payload.round_phase = (*root)["round"]["phase"].as_string();
	if (payload.round_phase.empty()) {
		payload.round_phase = map["phase"].as_string();
	}
	payload.round_kills = state["round_kills"].as_int(0);
	payload.round_killhs = state["round_killhs"].as_int(0);
	payload.mvps = player["match_stats"]["mvps"].as_int(0);
	out = payload;
	return true;
}

} // namespace playtape::logic
