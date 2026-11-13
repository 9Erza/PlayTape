#pragma once

#include "game_event.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <QJsonObject>

namespace playtape::core {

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

	QJsonObject to_json() const;
	static HighlightRule from_json(const QJsonObject &obj);
};

class HighlightRulesEngine {
public:
	static HighlightRulesEngine &instance();

	HighlightRulesEngine();
	~HighlightRulesEngine() = default;

	void load_defaults();
	void add_or_update_rule(const HighlightRule &rule);
	std::optional<HighlightRule> get_rule(const std::string &id) const;
	std::vector<HighlightRule> get_rules_for_game(const std::string &game_name) const;
	std::vector<HighlightRule> get_all_rules() const;

	// Evaluates event against active rules. If matched and cooldown passed,
	// returns the matching rule and updates cooldown timestamp.
	std::optional<HighlightRule> evaluate_event(const GameEvent &event, int64_t now_ms = 0);

	void reset_cooldowns();

	QJsonObject to_json() const;
	void from_json(const QJsonObject &obj);

private:
	mutable std::mutex mutex_;
	std::unordered_map<std::string, HighlightRule> rules_;
};

} // namespace playtape::core
