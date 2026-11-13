#include "highlight_rules.hpp"
#include <chrono>
#include <algorithm>
#include <QJsonArray>

namespace playtape::core {

bool HighlightRule::matches(const GameEvent &event) const
{
	if (!enabled) return false;

	if (!game_name.empty() && event.game_name != game_name) {
		return false;
	}

	if (event_type != GameEventType::Unknown && event.type != event_type) {
		return false;
	}

	if (event.streak_count < min_streak) {
		return false;
	}

	if (!subtype_filter.empty() && event.subtype != subtype_filter) {
		return false;
	}

	return true;
}

bool HighlightRule::is_in_cooldown(int64_t now_ms) const
{
	if (last_triggered_ms <= 0 || cooldown_sec <= 0) return false;
	int64_t diff = now_ms - last_triggered_ms;
	return diff < (static_cast<int64_t>(cooldown_sec) * 1000);
}

QJsonObject HighlightRule::to_json() const
{
	QJsonObject obj;
	obj["id"] = QString::fromStdString(id);
	obj["name"] = QString::fromStdString(name);
	obj["game_name"] = QString::fromStdString(game_name);
	obj["event_type"] = static_cast<int>(event_type);
	obj["subtype_filter"] = QString::fromStdString(subtype_filter);
	obj["min_streak"] = min_streak;
	obj["enabled"] = enabled;
	obj["priority"] = priority;
	obj["pre_roll_sec"] = pre_roll_sec;
	obj["post_roll_sec"] = post_roll_sec;
	obj["cooldown_sec"] = cooldown_sec;
	return obj;
}

HighlightRule HighlightRule::from_json(const QJsonObject &obj)
{
	HighlightRule r;
	r.id = obj["id"].toString().toStdString();
	r.name = obj["name"].toString().toStdString();
	r.game_name = obj["game_name"].toString().toStdString();
	r.event_type = static_cast<GameEventType>(obj["event_type"].toInt(0));
	r.subtype_filter = obj["subtype_filter"].toString().toStdString();
	r.min_streak = obj["min_streak"].toInt(1);
	r.enabled = obj["enabled"].toBool(true);
	r.priority = obj["priority"].toInt(5);
	r.pre_roll_sec = obj["pre_roll_sec"].toInt(15);
	r.post_roll_sec = obj["post_roll_sec"].toInt(8);
	r.cooldown_sec = obj["cooldown_sec"].toInt(30);
	return r;
}

HighlightRulesEngine &HighlightRulesEngine::instance()
{
	static HighlightRulesEngine engine;
	return engine;
}

HighlightRulesEngine::HighlightRulesEngine()
{
	load_defaults();
}

void HighlightRulesEngine::load_defaults()
{
	std::lock_guard<std::mutex> lock(mutex_);
	rules_.clear();

	// CS2 Rules
	{
		HighlightRule r;
		r.id = "cs2_multikill";
		r.name = "CS2 — Seria zabójstw (Multi-Kill)";
		r.game_name = "Counter-Strike 2";
		r.event_type = GameEventType::MultiKill;
		r.min_streak = 2;
		r.priority = 8;
		r.pre_roll_sec = 15;
		r.post_roll_sec = 8;
		r.cooldown_sec = 20;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "cs2_ace";
		r.name = "CS2 — As rundy (Ace 5K)";
		r.game_name = "Counter-Strike 2";
		r.event_type = GameEventType::Ace;
		r.min_streak = 5;
		r.priority = 10;
		r.pre_roll_sec = 20;
		r.post_roll_sec = 10;
		r.cooldown_sec = 30;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "cs2_round_win";
		r.name = "CS2 — Zwycięstwo rundy / MVP";
		r.game_name = "Counter-Strike 2";
		r.event_type = GameEventType::RoundEnd;
		r.subtype_filter = "Win";
		r.min_streak = 1;
		r.priority = 6;
		r.pre_roll_sec = 12;
		r.post_roll_sec = 6;
		r.cooldown_sec = 45;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "cs2_single_kill";
		r.name = "CS2 — Pojedyncze zabójstwo (Kill)";
		r.game_name = "Counter-Strike 2";
		r.event_type = GameEventType::Kill;
		r.min_streak = 1;
		r.priority = 3;
		r.pre_roll_sec = 10;
		r.post_roll_sec = 5;
		r.cooldown_sec = 30;
		r.enabled = false; // Disabled by default to avoid clip clutter
		rules_[r.id] = r;
	}

	// LoL Rules
	{
		HighlightRule r;
		r.id = "lol_multikill";
		r.name = "LoL — Seria zabójstw (Double / Triple / Penta)";
		r.game_name = "League of Legends";
		r.event_type = GameEventType::MultiKill;
		r.min_streak = 2;
		r.priority = 8;
		r.pre_roll_sec = 15;
		r.post_roll_sec = 8;
		r.cooldown_sec = 20;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "lol_objective";
		r.name = "LoL — Kluczowy cel (Baron / Smok / Herald)";
		r.game_name = "League of Legends";
		r.event_type = GameEventType::Objective;
		r.min_streak = 1;
		r.priority = 9;
		r.pre_roll_sec = 15;
		r.post_roll_sec = 10;
		r.cooldown_sec = 30;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "lol_ace";
		r.name = "LoL — As drużynowy (Ace)";
		r.game_name = "League of Legends";
		r.event_type = GameEventType::Ace;
		r.min_streak = 1;
		r.priority = 9;
		r.pre_roll_sec = 15;
		r.post_roll_sec = 8;
		r.cooldown_sec = 30;
		r.enabled = true;
		rules_[r.id] = r;
	}
	{
		HighlightRule r;
		r.id = "lol_single_kill";
		r.name = "LoL — Pojedyncze zabójstwo bohatera";
		r.game_name = "League of Legends";
		r.event_type = GameEventType::Kill;
		r.min_streak = 1;
		r.priority = 4;
		r.pre_roll_sec = 12;
		r.post_roll_sec = 6;
		r.cooldown_sec = 30;
		r.enabled = false;
		rules_[r.id] = r;
	}
}

void HighlightRulesEngine::add_or_update_rule(const HighlightRule &rule)
{
	std::lock_guard<std::mutex> lock(mutex_);
	rules_[rule.id] = rule;
}

std::optional<HighlightRule> HighlightRulesEngine::get_rule(const std::string &id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = rules_.find(id);
	if (it != rules_.end()) {
		return it->second;
	}
	return std::nullopt;
}

std::vector<HighlightRule> HighlightRulesEngine::get_rules_for_game(const std::string &game_name) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<HighlightRule> result;
	for (const auto &[id, r] : rules_) {
		if (r.game_name.empty() || r.game_name == game_name) {
			result.push_back(r);
		}
	}
	std::sort(result.begin(), result.end(), [](const HighlightRule &a, const HighlightRule &b) {
		return a.priority > b.priority;
	});
	return result;
}

std::vector<HighlightRule> HighlightRulesEngine::get_all_rules() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<HighlightRule> result;
	for (const auto &[id, r] : rules_) {
		result.push_back(r);
	}
	std::sort(result.begin(), result.end(), [](const HighlightRule &a, const HighlightRule &b) {
		return a.priority > b.priority;
	});
	return result;
}

std::optional<HighlightRule> HighlightRulesEngine::evaluate_event(const GameEvent &event, int64_t now_ms)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (now_ms <= 0) {
		now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count();
	}

	HighlightRule *best_match = nullptr;
	for (auto &[id, rule] : rules_) {
		if (rule.matches(event)) {
			if (!rule.is_in_cooldown(now_ms)) {
				if (!best_match || rule.priority > best_match->priority) {
					best_match = &rule;
				}
			}
		}
	}

	if (best_match) {
		best_match->last_triggered_ms = now_ms;
		return *best_match;
	}

	return std::nullopt;
}

void HighlightRulesEngine::reset_cooldowns()
{
	std::lock_guard<std::mutex> lock(mutex_);
	for (auto &[id, rule] : rules_) {
		rule.last_triggered_ms = 0;
	}
}

QJsonObject HighlightRulesEngine::to_json() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	QJsonObject root;
	QJsonArray arr;
	for (const auto &[id, rule] : rules_) {
		arr.append(rule.to_json());
	}
	root["rules"] = arr;
	return root;
}

void HighlightRulesEngine::from_json(const QJsonObject &obj)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (obj.contains("rules")) {
		QJsonArray arr = obj["rules"].toArray();
		for (const auto &val : arr) {
			HighlightRule r = HighlightRule::from_json(val.toObject());
			if (!r.id.empty()) {
				rules_[r.id] = r;
			}
		}
	}
}

} // namespace playtape::core
