#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>
#include <functional>
#include <QJsonObject>

namespace playtape::core {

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
	std::string game_name;                  // "Counter-Strike 2", "League of Legends"
	std::string game_id;                    // "steam:730", "lol"
	std::string provider_name;              // "cs2_gsi", "lol_live_client"
	GameEventType type = GameEventType::Unknown;
	std::string subtype;                    // "DoubleKill", "TripleKill", "Ace", "Baron", "Dragon"
	std::string description;                // "CS2: Triple Kill", "LoL: Baron Steal"
	int64_t timestamp_ms = 0;               // Event occurrence time in ms
	int priority = 5;                       // 1 (low) to 10 (critical)
	int streak_count = 1;                   // Number of kills in sequence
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

	inline QJsonObject to_json() const
	{
		QJsonObject obj;
		obj["game_name"] = QString::fromStdString(game_name);
		obj["game_id"] = QString::fromStdString(game_id);
		obj["provider_name"] = QString::fromStdString(provider_name);
		obj["type"] = QString::fromStdString(type_to_string());
		obj["subtype"] = QString::fromStdString(subtype);
		obj["description"] = QString::fromStdString(description);
		obj["timestamp_ms"] = static_cast<qint64>(timestamp_ms);
		obj["priority"] = priority;
		obj["streak_count"] = streak_count;
		QJsonObject d;
		for (const auto &[k, v] : details) {
			d[QString::fromStdString(k)] = QString::fromStdString(v);
		}
		obj["details"] = d;
		return obj;
	}
};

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
