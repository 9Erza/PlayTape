#pragma once

// T-02b: game events and the highlight rule engine, without Qt/OBS dependency.
// JSON (de)serialization stays in the plugin (core/highlight_rules.cpp).

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace playtape::logic {

enum class GameEventType {
	Unknown = 0,
	Kill = 1,
	MultiKill = 2,
	RoundEnd = 3,
	Objective = 4,
	Ace = 5,
	Death = 6,
	Custom = 7
};

struct GameEvent {
	std::string game_name;     // "Counter-Strike 2", "League of Legends"
	std::string game_id;       // "steam:730", "lol"
	std::string provider_name; // "cs2_gsi", "lol_live_client"
	GameEventType type = GameEventType::Unknown;
	std::string subtype;       // "DoubleKill", "TripleKill", "Ace", "Baron", "Dragon"
	std::string description;   // "CS2: Triple Kill", "LoL: Baron Steal"
	int64_t timestamp_ms = 0;  // Event occurrence time in ms
	int priority = 5;          // 1 (low) to 10 (critical)
	int streak_count = 1;      // Number of kills in sequence
	std::unordered_map<std::string, std::string> details;

	inline std::string type_to_string() const
	{
		switch (type) {
		case GameEventType::Kill: return "Kill";
		case GameEventType::MultiKill: return "MultiKill";
		case GameEventType::RoundEnd: return "RoundEnd";
		case GameEventType::Objective: return "Objective";
		case GameEventType::Ace: return "Ace";
		case GameEventType::Death: return "Death";
		case GameEventType::Custom: return "Custom";
		default: return "Unknown";
		}
	}

	inline static GameEventType string_to_type(const std::string &str)
	{
		if (str == "Kill") return GameEventType::Kill;
		if (str == "MultiKill") return GameEventType::MultiKill;
		if (str == "RoundEnd") return GameEventType::RoundEnd;
		if (str == "Objective") return GameEventType::Objective;
		if (str == "Ace") return GameEventType::Ace;
		if (str == "Death") return GameEventType::Death;
		if (str == "Custom") return GameEventType::Custom;
		return GameEventType::Unknown;
	}
};

struct HighlightRule {
	std::string id;
	std::string name;
	std::string game_name;
	GameEventType event_type = GameEventType::Unknown;
	std::string subtype_filter; // empty = any subtype, or specific e.g. "Baron"
	int min_streak = 1;
	bool enabled = true;
	int priority = 5;
	int pre_roll_sec = 15;
	int post_roll_sec = 8;
	int cooldown_sec = 30;
	int64_t last_triggered_ms = 0;

	bool matches(const GameEvent &event) const;
	bool is_in_cooldown(int64_t now_ms) const;
};

class HighlightRulesEngine {
public:
	HighlightRulesEngine();

	void load_defaults();
	void add_or_update_rule(const HighlightRule &rule);
	std::optional<HighlightRule> get_rule(const std::string &id) const;
	std::vector<HighlightRule> get_rules_for_game(const std::string &game_name) const;
	std::vector<HighlightRule> get_all_rules() const;

	// Evaluates event against active rules. If matched and cooldown passed,
	// returns the matching rule and updates cooldown timestamp.
	std::optional<HighlightRule> evaluate_event(const GameEvent &event, int64_t now_ms = 0);

	void reset_cooldowns();

private:
	mutable std::mutex mutex_;
	std::unordered_map<std::string, HighlightRule> rules_;
};

} // namespace playtape::logic
