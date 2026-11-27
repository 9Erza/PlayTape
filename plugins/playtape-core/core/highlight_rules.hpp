#pragma once

// T-02b: rule matching lives in playtape-logic. This header adds Qt JSON persistence.

#include "game_event.hpp"

#include <QJsonObject>
#include <string>

namespace playtape::core {

using logic::HighlightRule;

QJsonObject highlight_rule_to_json(const HighlightRule &rule);
HighlightRule highlight_rule_from_json(const QJsonObject &obj);

class HighlightRulesEngine : public logic::HighlightRulesEngine {
public:
	static HighlightRulesEngine &instance();

	QJsonObject to_json() const;
	void from_json(const QJsonObject &obj);
};

} // namespace playtape::core
