#pragma once

// T-02b: the event model lives in playtape-logic; Qt JSON helpers stay here.

#include "playtape/logic/highlight_rules.hpp"

#include <functional>
#include <QJsonObject>
#include <QString>

namespace playtape::core {

using logic::GameEvent;
using logic::GameEventType;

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
