#pragma once

#include "game_identity.hpp"
#include "game_session.hpp"
#include "game_catalog.hpp"
#include "platform/windows/game_process_monitor.hpp"

#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <unordered_map>
#include <functional>

namespace playtape {

using SessionStateCallback = std::function<void(const GameSessionInfo &session)>;

class GameDiscoveryService {
public:
	static GameDiscoveryService &instance();

	bool initialize();
	void shutdown();

	bool is_initialized() const { return initialized_.load(); }

	// Session queries
	GameSessionInfo current_session() const;
	GameIdentity current_candidate() const;

	// Listener registration
	void add_session_listener(void *subscriber, SessionStateCallback callback);
	void remove_session_listener(void *subscriber);

	// Catalog access
	GameCatalog &catalog() { return catalog_; }
	const GameCatalog &catalog() const { return catalog_; }

	// Manual override / test hooks
	void trigger_process_event(const platform::ForegroundWindowEvent &evt);

	// D-01a: the user decides about the current unknown candidate (main thread).
	bool mark_candidate_as_game(); // remembered in Config, recording starts right away
	bool ignore_candidate();       // never recorded again
	// The last unknown app that ran full screen (empty exe_name when none). Survives focusing PlayTape.
	GameIdentity pending_unknown_game() const;
	void apply_user_lists();       // loads both lists from Config into the catalog

private:
	GameDiscoveryService();
	~GameDiscoveryService();

	void handle_foreground_event(const platform::ForegroundWindowEvent &evt);
	void reconciliation_thread_proc();
	void notify_listeners(const GameSessionInfo &session);
	void deliver_to_listeners(const GameSessionInfo &session); // main thread only
	void finish_exit_transition(uint32_t pid);

	std::atomic<bool> initialized_{false};
	std::atomic<bool> stop_reconciliation_{false};

	mutable std::mutex state_mutex_;
	GameSessionInfo active_session_;
	GameIdentity current_candidate_;
	platform::ForegroundWindowEvent last_candidate_event_; // D-01a: replayed after "this is a game"
	GameIdentity pending_unknown_;                         // D-01a: last full-screen unknown app

	GameCatalog catalog_;
	platform::GameProcessMonitor monitor_;

	std::thread reconciliation_thread_;
	std::condition_variable reconciliation_cv_;

	mutable std::mutex listeners_mutex_;
	std::unordered_map<void *, SessionStateCallback> listeners_;
};

} // namespace playtape
