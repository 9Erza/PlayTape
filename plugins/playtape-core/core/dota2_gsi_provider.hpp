#pragma once

// SC-08: Smart Clips for Dota 2 through Valve Game State Integration. Dota 2 posts to the same
// local GSI server as CS2 (CS2GameEventProvider owns the socket and forwards payloads with
// provider.appid 570 here), with the same port and auth token. The cfg goes to
// "<Dota 2>/game/dota/cfg/gamestate_integration/" and is written only on an explicit user action
// (like SC-07/REL-12). Dota 2 sends GSI only with the launch option -gamestateintegration.

#include "game_event.hpp"
#include "playtape/logic/dota2_gsi.hpp"

#include <QString>

#include <atomic>
#include <mutex>
#include <string>
#include <string_view>

namespace playtape::core {

class Dota2GameEventProvider : public IGameEventProvider {
public:
	explicit Dota2GameEventProvider(const std::string &auth_token = "");

	std::string provider_name() const override { return "dota2_gsi"; }
	std::string target_game_name() const override { return "Dota 2"; }
	bool is_running() const override { return is_running_; }
	bool is_connected() const override;
	std::string status_message() const override;

	// No socket of its own: start/stop only switch event processing (the CS2 server listens).
	bool start() override;
	void stop() override;
	void set_event_callback(GameEventListener listener) override;

	void set_auth_token(const std::string &token);
	void set_port_for_status(int port) { port_ = port; }

	// Authenticates (non-empty token, appid 570) and emits the highlights. false when rejected.
	bool process_payload(const logic::Dota2GsiPayload &payload, int64_t now_ms = 0);
	// Parses a raw GSI body first; false for invalid JSON or a rejected payload.
	bool process_body(std::string_view body, int64_t now_ms = 0);

	// cfg management (custom_dir = the "gamestate_integration" folder; tests only)
	static std::string find_dota2_gsi_dir();
	static QString gsi_config_content(int port, const std::string &auth_token);
	static bool install_gsi_config(int port, const std::string &auth_token, const std::string &custom_dir = "");
	static bool uninstall_gsi_config(const std::string &custom_dir = "");
	static bool is_gsi_config_installed(const std::string &custom_dir = "");

	static GameEvent to_game_event(const logic::Dota2Highlight &highlight, int64_t now_ms);

private:
	mutable std::mutex mutex_;
	std::string auth_token_;
	GameEventListener listener_;
	logic::Dota2EventTracker tracker_;
	std::atomic<bool> is_running_{false};
	std::atomic<int64_t> last_payload_ms_{0};
	int port_ = 31337;
};

} // namespace playtape::core
