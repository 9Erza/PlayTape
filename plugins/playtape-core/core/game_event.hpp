#pragma once

// T-02b: the event model lives in playtape-logic; Qt JSON helpers stay here.

#include "playtape/logic/highlight_rules.hpp"

#include <functional>
#include <QJsonObject>
#include <QString>

namespace playtape::core {

using logic::GameEvent;
using logic::GameEventType;

inline QJsonObject game_event_to_json(const GameEvent &event)
{
	QJsonObject obj;
	obj["game_name"] = QString::fromStdString(event.game_name);
	obj["game_id"] = QString::fromStdString(event.game_id);
	obj["provider_name"] = QString::fromStdString(event.provider_name);
	obj["type"] = QString::fromStdString(event.type_to_string());
	obj["subtype"] = QString::fromStdString(event.subtype);
	obj["description"] = QString::fromStdString(event.description);
	obj["timestamp_ms"] = static_cast<qint64>(event.timestamp_ms);
	obj["priority"] = event.priority;
	obj["streak_count"] = event.streak_count;
	QJsonObject d;
	for (const auto &[k, v] : event.details) {
		d[QString::fromStdString(k)] = QString::fromStdString(v);
	}
	obj["details"] = d;
	return obj;
}

using GameEventListener = std::function<void(const GameEvent &)>;

class IGameEventProvider {
public:
	virtual ~IGameEventProvider() = default;
	virtual std::string provider_name() const = 0;
	virtual std::string target_game_name() const = 0;
	virtual bool is_running() const = 0;
	virtual bool is_connected() const = 0;
	virtual std::string status_message() const = 0;

	virtual bool start() = 0;
	virtual void stop() = 0;

	virtual void set_event_callback(GameEventListener listener) = 0;
};

} // namespace playtape::core
