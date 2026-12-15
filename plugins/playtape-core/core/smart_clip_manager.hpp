#pragma once

#include "config.hpp"
#include "game_event.hpp"
#include "cs2_gsi_provider.hpp"
#include "lol_api_provider.hpp"
#include "dota2_gsi_provider.hpp"
#include "highlight_rules.hpp"
#include "smart_clip_scheduler.hpp"
#include "game_session.hpp"

#include <memory>
#include <string>
#include <mutex>
#include <functional>
#include <unordered_map>

namespace playtape::core {

using SmartClipStatusListener = std::function<void()>;

// Threading (R-04): call public methods from the Qt main thread only; see core/main_thread.hpp.
class SmartClipManager {
public:
	static SmartClipManager &instance();

	bool initialize();
	void shutdown();
	bool is_initialized() const { return initialized_; }

	void set_test_mode(bool test_mode);
	bool is_test_mode() const { return test_mode_; }

	// Session handling
	void handle_game_session_changed(const playtape::GameSessionInfo &session);

	// Event handling
	void handle_game_event(const GameEvent &event);

	// Status and diagnostics
	bool is_cs2_running() const;
	bool is_cs2_connected() const;

	bool is_lol_running() const;
	bool is_lol_connected() const;
	// SC-04: true only while a League of Legends match is in an active session.
	bool has_lol_session() const;

	// SC-08: Dota 2 events come through the shared GSI server (see CS2GameEventProvider).
	bool is_dota2_running() const;
	bool is_dota2_connected() const;

	std::string combined_telemetry_status() const;

	// Config sync
	void refresh_configuration();

	// Observer
	void add_status_listener(void *subscriber, SmartClipStatusListener listener);
	void remove_status_listener(void *subscriber);

private:
	SmartClipManager();
	~SmartClipManager();

	void notify_status_changed();

	// Per-provider halves of refresh_configuration(); called with mutex_ held.
	void refresh_cs2_provider();
	void refresh_dota2_provider();
	void refresh_lol_provider();
	// Providers to start for the active game in handle_game_session_changed().
	void start_providers_for_game(const std::string &game_name);
	bool event_provider_enabled(const GameEvent &event) const;
	std::string connected_telemetry_status() const;
	std::string waiting_telemetry_status(const ConfigData &cfg) const;

public:
	// SC-01: generate and persist the CS2 GSI token if missing; returns the token.
	static std::string ensure_cs2_gsi_token();
	static int effective_cs2_gsi_port();

private:

	bool initialized_ = false;
	bool test_mode_ = false;
	bool lol_session_active_ = false;

	std::unique_ptr<CS2GameEventProvider> cs2_provider_;
	std::unique_ptr<LoLGameEventProvider> lol_provider_;
	std::unique_ptr<Dota2GameEventProvider> dota2_provider_;

	mutable std::mutex mutex_;
	std::unordered_map<void *, SmartClipStatusListener> status_listeners_;
};

} // namespace playtape::core
