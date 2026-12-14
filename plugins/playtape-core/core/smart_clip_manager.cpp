#include "smart_clip_manager.hpp"
#include "core_text.hpp"
#include "config.hpp"
#include "logger.hpp"

namespace playtape::core {
namespace {

template <typename Provider>
void start_if_stopped(Provider *provider)
{
	if (!provider) {
		return;
	}
	if (!provider->is_running()) {
		provider->start();
	}
}

template <typename Provider>
void stop_if_running(Provider *provider)
{
	if (!provider) {
		return;
	}
	if (provider->is_running()) {
		provider->stop();
	}
}

} // namespace

SmartClipManager &SmartClipManager::instance()
{
	static SmartClipManager manager;
	return manager;
}

SmartClipManager::SmartClipManager()
{
}

SmartClipManager::~SmartClipManager()
{
	shutdown();
}

std::string SmartClipManager::ensure_cs2_gsi_token()
{
	auto &data = Config::instance().data();
	if (CS2GameEventProvider::ensure_auth_token(data.cs2_gsi_auth_token)) {
		Config::instance().save();
		Logger::info("SmartClipManager: generated a new CS2 GSI auth token.");
	}
	return data.cs2_gsi_auth_token;
}

int SmartClipManager::effective_cs2_gsi_port()
{
	const int port = Config::instance().data().cs2_gsi_port;
	return port > 0 ? port : 31337;
}

bool SmartClipManager::initialize()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_) return true;

	const auto &cfg = Config::instance().data();

	cs2_provider_ = std::make_unique<CS2GameEventProvider>(effective_cs2_gsi_port(), ensure_cs2_gsi_token());

	lol_provider_ = std::make_unique<LoLGameEventProvider>(1000);

	// SC-08: Dota 2 shares the CS2 GSI server (port and token); the server forwards appid 570.
	dota2_provider_ = std::make_unique<Dota2GameEventProvider>(cs2_provider_->auth_token());
	dota2_provider_->set_port_for_status(effective_cs2_gsi_port());
	dota2_provider_->set_event_callback([this](const GameEvent &ev) {
		handle_game_event(ev);
	});
	cs2_provider_->set_dota2_forwarder([this](std::string_view body) {
		return dota2_provider_ && dota2_provider_->process_body(body);
	});

	cs2_provider_->set_event_callback([this](const GameEvent &ev) {
		handle_game_event(ev);
	});

	lol_provider_->set_event_callback([this](const GameEvent &ev) {
		handle_game_event(ev);
	});

	if (cfg.smart_clips_active() && !test_mode_) {
		if (cfg.smart_cs2_enabled || cfg.smart_dota2_enabled) {
			cs2_provider_->start(); // the GSI server, also for Dota 2 (SC-08)
			// REL-12: alpha never writes the CS2 GSI cfg automatically. The
			// settings page exposes an explicit Install/Remove action instead.
		}
		if (cfg.smart_dota2_enabled) {
			dota2_provider_->start();
		}
		// SC-04: the LoL provider polls the local Live Client API; start it only when a
		// League of Legends match session is detected (see handle_game_session_changed).
	}

	initialized_ = true;
	Logger::info("SmartClipManager: Initialized successfully");
	return true;
}

void SmartClipManager::shutdown()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!initialized_) return;

	if (cs2_provider_) {
		cs2_provider_->stop();
	}
	if (lol_provider_) {
		lol_provider_->stop();
	}
	if (dota2_provider_) {
		dota2_provider_->stop();
	}
	lol_session_active_ = false;

	SmartClipScheduler::instance().cancel_pending();

	initialized_ = false;
	Logger::info("SmartClipManager: Shutdown completed");
}

void SmartClipManager::set_test_mode(bool test_mode)
{
	test_mode_ = test_mode;
	SmartClipScheduler::instance().set_test_mode(test_mode);
}

void SmartClipManager::refresh_configuration()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!initialized_) return;

		refresh_cs2_provider();
		refresh_dota2_provider();
		refresh_lol_provider();
	}

	notify_status_changed();
}

void SmartClipManager::refresh_cs2_provider()
{
	if (!cs2_provider_) {
		return;
	}
	const auto &cfg = Config::instance().data();
	cs2_provider_->set_port(effective_cs2_gsi_port());
	cs2_provider_->set_auth_token(ensure_cs2_gsi_token());

	// The shared GSI server runs for CS2 or Dota 2 (SC-08).
	const bool server_wanted = cfg.smart_cs2_enabled || cfg.smart_dota2_enabled;
	const bool clips_allowed = cfg.smart_clips_active() && !test_mode_;
	if (clips_allowed && server_wanted) {
		start_if_stopped(cs2_provider_.get());
		return;
	}
	stop_if_running(cs2_provider_.get());
	// REL-12: do not delete files from the game folder when Smart Clips is
	// disabled. An existing GSI cfg is left untouched; the settings page
	// offers an explicit Remove action.
}

void SmartClipManager::refresh_dota2_provider()
{
	if (!dota2_provider_) {
		return;
	}
	const auto &cfg = Config::instance().data();
	dota2_provider_->set_auth_token(ensure_cs2_gsi_token());
	dota2_provider_->set_port_for_status(effective_cs2_gsi_port());
	const bool clips_allowed = cfg.smart_clips_active() && !test_mode_;
	if (clips_allowed && cfg.smart_dota2_enabled) {
		dota2_provider_->start();
		return;
	}
	stop_if_running(dota2_provider_.get());
}

void SmartClipManager::refresh_lol_provider()
{
	if (!lol_provider_) {
		return;
	}
	const auto &cfg = Config::instance().data();
	const bool polling_wanted = cfg.smart_clips_active() && cfg.smart_lol_enabled && lol_session_active_;
	if (polling_wanted && !test_mode_) {
		start_if_stopped(lol_provider_.get());
		return;
	}
	stop_if_running(lol_provider_.get());
}

void SmartClipManager::handle_game_session_changed(const playtape::GameSessionInfo &session)
{
	const auto &cfg = Config::instance().data();
	const bool lol_session =
		session.has_active_game() && session.identity.game_name == "League of Legends";
	{
		std::lock_guard<std::mutex> lock(mutex_);
		lol_session_active_ = lol_session;
	}

	if (!cfg.smart_clips_active() || test_mode_) return;

	if (session.has_active_game()) {
		start_providers_for_game(session.identity.game_name);
	}

	// SC-04: stop polling the Live Client API as soon as the match ends (or when another
	// game is detected). The LoL client alone does not start the provider.
	if (!lol_session) {
		stop_if_running(lol_provider_.get());
	}

	notify_status_changed();
}

void SmartClipManager::start_providers_for_game(const std::string &game_name)
{
	const auto &cfg = Config::instance().data();
	// REL-12: no automatic GSI writes on game start; the cfg is installed explicitly
	// from Settings -> Smart Clips. SC-08: Dota 2 also needs the shared GSI server.
	if (game_name == "Counter-Strike 2" && cfg.smart_cs2_enabled) {
		start_if_stopped(cs2_provider_.get());
	} else if (game_name == "Dota 2" && cfg.smart_dota2_enabled) {
		start_if_stopped(cs2_provider_.get());
		start_if_stopped(dota2_provider_.get());
	} else if (game_name == "League of Legends" && cfg.smart_lol_enabled) {
		start_if_stopped(lol_provider_.get());
	}
}

bool SmartClipManager::event_provider_enabled(const GameEvent &event) const
{
	if (test_mode_) {
		return true;
	}
	const auto &cfg = Config::instance().data();
	if (event.game_name == "Counter-Strike 2") {
		return cfg.smart_cs2_enabled;
	}
	if (event.game_name == "League of Legends") {
		return cfg.smart_lol_enabled;
	}
	if (event.game_name == "Dota 2") {
		return cfg.smart_dota2_enabled;
	}
	return true;
}

void SmartClipManager::handle_game_event(const GameEvent &event)
{
	const auto &cfg = Config::instance().data();
	if (!cfg.smart_clips_active() && !test_mode_) {
		return;
	}
	if (!event_provider_enabled(event)) {
		return;
	}

	Logger::info("SmartClipManager: Received event '" + event.description + "' from " + event.provider_name);

	auto matched_rule = HighlightRulesEngine::instance().evaluate_event(event);
	if (matched_rule.has_value()) {
		Logger::info("SmartClipManager: Matched rule '" + matched_rule->name + "', scheduling highlight clip");
		SmartClipScheduler::instance().schedule_event(event, *matched_rule);
		notify_status_changed();
	} else {
		Logger::debug("SmartClipManager: Event ignored (no active rule or in cooldown)");
	}
}

bool SmartClipManager::is_cs2_running() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return cs2_provider_ ? cs2_provider_->is_running() : false;
}

bool SmartClipManager::is_cs2_connected() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return cs2_provider_ ? cs2_provider_->is_connected() : false;
}

bool SmartClipManager::is_lol_running() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lol_provider_ ? lol_provider_->is_running() : false;
}

bool SmartClipManager::has_lol_session() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lol_session_active_;
}

bool SmartClipManager::is_dota2_running() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return dota2_provider_ ? dota2_provider_->is_running() : false;
}

bool SmartClipManager::is_dota2_connected() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return dota2_provider_ ? dota2_provider_->is_connected() : false;
}

bool SmartClipManager::is_lol_connected() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lol_provider_ ? lol_provider_->is_connected() : false;
}

std::string SmartClipManager::connected_telemetry_status() const
{
	if (is_cs2_connected()) {
		return core_text("PlayTape.Smart.StatusCs2", "Smart Clips: Połączono z CS2 GSI • Oczekiwanie na zdarzenia");
	}
	if (is_dota2_connected()) {
		return core_text("PlayTape.Smart.StatusDota2", "Smart Clips: Połączono z Dota 2 GSI • Oczekiwanie na zdarzenia");
	}
	if (is_lol_connected()) {
		return core_text("PlayTape.Smart.StatusLol", "Smart Clips: Połączono z Riot Live Client API • Oczekiwanie na zdarzenia");
	}
	return {};
}

std::string SmartClipManager::combined_telemetry_status() const
{
	const auto &cfg = Config::instance().data();
	if (!cfg.smart_clips_active()) {
		return core_text("PlayTape.Smart.StatusOff", "Smart Clips: Wyłączone");
	}

	if (const std::string connected = connected_telemetry_status(); !connected.empty()) {
		return connected;
	}

	return waiting_telemetry_status(cfg);
}

std::string SmartClipManager::waiting_telemetry_status(const ConfigData &cfg) const
{
	if (is_dota2_running() && !cfg.smart_cs2_enabled) {
		return core_text_arg("PlayTape.Smart.StatusDota2Waiting", "Smart Clips: Dota 2 GSI (%1) • Oczekiwanie na grę",
				     std::to_string(effective_cs2_gsi_port()));
	}

	if (is_cs2_running() && is_lol_running()) {
		return core_text("PlayTape.Smart.StatusBoth", "Smart Clips: Aktywne nasłuchiwanie zdarzeń (CS2 + LoL)");
	}

	if (is_cs2_running()) {
		return core_text_arg("PlayTape.Smart.StatusCs2Waiting", "Smart Clips: CS2 GSI (%1) • Oczekiwanie na grę", std::to_string(cfg.cs2_gsi_port));
	}

	if (is_lol_running()) {
		return core_text("PlayTape.Smart.StatusLolWaiting", "Smart Clips: Riot API (2999) • Oczekiwanie na grę");
	}

	return core_text("PlayTape.Smart.StatusNoModules", "Smart Clips: Włączone • Brak aktywnych modułów gier");
}

void SmartClipManager::add_status_listener(void *subscriber, SmartClipStatusListener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	status_listeners_[subscriber] = listener;
}

void SmartClipManager::remove_status_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(mutex_);
	status_listeners_.erase(subscriber);
}

void SmartClipManager::notify_status_changed()
{
	std::vector<SmartClipStatusListener> targets;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		for (const auto &[sub, cb] : status_listeners_) {
			if (cb) targets.push_back(cb);
		}
	}
	for (const auto &cb : targets) {
		cb();
	}
}

} // namespace playtape::core
