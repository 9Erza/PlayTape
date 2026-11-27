#include "highlight_rules.hpp"

#include <QJsonArray>

namespace playtape::core {

QJsonObject highlight_rule_to_json(const HighlightRule &rule)
{
	QJsonObject obj;
	obj["id"] = QString::fromStdString(rule.id);
	obj["name"] = QString::fromStdString(rule.name);
	obj["game_name"] = QString::fromStdString(rule.game_name);
	obj["event_type"] = static_cast<int>(rule.event_type);
	obj["subtype_filter"] = QString::fromStdString(rule.subtype_filter);
	obj["min_streak"] = rule.min_streak;
	obj["enabled"] = rule.enabled;
	obj["priority"] = rule.priority;
	obj["pre_roll_sec"] = rule.pre_roll_sec;
	obj["post_roll_sec"] = rule.post_roll_sec;
	obj["cooldown_sec"] = rule.cooldown_sec;
	return obj;
}

HighlightRule highlight_rule_from_json(const QJsonObject &obj)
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

QJsonObject HighlightRulesEngine::to_json() const
{
	QJsonObject root;
	QJsonArray arr;
	for (const auto &rule : get_all_rules()) {
		arr.append(highlight_rule_to_json(rule));
	}
	root["rules"] = arr;
	return root;
}

void HighlightRulesEngine::from_json(const QJsonObject &obj)
{
	if (obj.contains("rules")) {
		QJsonArray arr = obj["rules"].toArray();
		for (const auto &val : arr) {
			HighlightRule r = highlight_rule_from_json(val.toObject());
			if (!r.id.empty()) {
				add_or_update_rule(r);
			}
		}
	}
}

} // namespace playtape::core
