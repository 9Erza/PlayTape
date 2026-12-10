#pragma once

#include "playtape/logic/game_identity.hpp"

#include <chrono>
#include <string>
#include <cstdio>

namespace playtape {

enum class GameSessionState {
	NotRunning,
	Candidate,
	GameRunningForeground,
	GameRunningBackground,
	GameExited,
	DetectionUnavailable
};

inline const char *game_session_state_to_string(GameSessionState state)
{
	switch (state) {
	case GameSessionState::NotRunning:
		return "NotRunning";
	case GameSessionState::Candidate:
		return "Candidate";
	case GameSessionState::GameRunningForeground:
		return "GameRunningForeground";
	case GameSessionState::GameRunningBackground:
		return "GameRunningBackground";
	case GameSessionState::GameExited:
		return "GameExited";
	case GameSessionState::DetectionUnavailable:
		return "DetectionUnavailable";
	default:
		return "Unknown";
	}
}

inline const char *game_session_state_to_locale_key(GameSessionState state)
{
	switch (state) {
	case GameSessionState::NotRunning:
		return "PlayTape.SessionState.NotRunning";
	case GameSessionState::Candidate:
		return "PlayTape.SessionState.Candidate";
	case GameSessionState::GameRunningForeground:
		return "PlayTape.SessionState.Foreground";
	case GameSessionState::GameRunningBackground:
		return "PlayTape.SessionState.Background";
	case GameSessionState::GameExited:
		return "PlayTape.SessionState.Exited";
	case GameSessionState::DetectionUnavailable:
		return "PlayTape.SessionState.Unavailable";
	default:
		return "PlayTape.Status.None";
	}
}

struct GameSessionInfo {
	GameIdentity identity;
	GameSessionState state = GameSessionState::NotRunning;
	std::chrono::steady_clock::time_point session_start_time;
	std::chrono::steady_clock::time_point state_change_time;

	bool has_active_game() const
	{
		return state == GameSessionState::GameRunningForeground ||
		       state == GameSessionState::GameRunningBackground;
	}

	int64_t duration_seconds() const
	{
		if (!has_active_game() && state != GameSessionState::GameExited) {
			return 0;
		}
		auto end_pt = (state == GameSessionState::GameExited) ? state_change_time : std::chrono::steady_clock::now();
		return std::chrono::duration_cast<std::chrono::seconds>(end_pt - session_start_time).count();
	}

	std::string duration_formatted() const
	{
		int64_t total = duration_seconds();
		if (total < 0) {
			total = 0;
		}
		int64_t hours = total / 3600;
		int64_t minutes = (total % 3600) / 60;
		int64_t seconds = total % 60;

		char buf[32];
		std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld", static_cast<long long>(hours),
			      static_cast<long long>(minutes), static_cast<long long>(seconds));
		return std::string(buf);
	}

	void start(const GameIdentity &ident)
	{
		identity = ident;
		state = GameSessionState::GameRunningForeground;
		session_start_time = std::chrono::steady_clock::now();
		state_change_time = session_start_time;
	}

	void set_state(GameSessionState new_state)
	{
		state = new_state;
		state_change_time = std::chrono::steady_clock::now();
	}

	void reset()
	{
		identity.clear();
		state = GameSessionState::NotRunning;
		session_start_time = {};
		state_change_time = {};
	}
};

} // namespace playtape
