#include "smart_clip_manager.hpp"
#include "core_text.hpp"
#include "config.hpp"
#include "logger.hpp"

namespace playtape::core {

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

	cs2_provider_->set_event_callback([this](const GameEvent &ev) {
		handle_game_event(ev);
	});

	lol_provider_->set_event_callback([this](const GameEvent &ev) {
		handle_game_event(ev);
	});

	if (cfg.smart_clips_enabled && !test_mode_) {
		if (cfg.smart_cs2_enabled) {
			cs2_provider_->start();
			// Attempt safe auto-install of GSI cfg if CS2 directory exists
			// SC-01: rewrite the cfg when port/token differ (e.g. old file with an empty token)
			if (!CS2GameEventProvider::is_gsi_config_current(effective_cs2_gsi_port(), ensure_cs2_gsi_token())) {
				CS2GameEventProvider::install_gsi_config(effective_cs2_gsi_port(), ensure_cs2_gsi_token());
			}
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
	const auto &cfg = Config::instance().data();

	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!initialized_) return;

		if (cs2_provider_) {
			cs2_provider_->set_port(effective_cs2_gsi_port());
			cs2_provider_->set_auth_token(ensure_cs2_gsi_token());

			if (cfg.smart_clips_enabled && cfg.smart_cs2_enabled && !test_mode_) {
				if (!cs2_provider_->is_running()) {
					cs2_provider_->start();
				}
			} else {
				if (cs2_provider_->is_running()) {
					cs2_provider_->stop();
				}
			}
		}

		if (lol_provider_) {
			if (cfg.smart_clips_enabled && cfg.smart_lol_enabled && lol_session_active_ && !test_mode_) {
				if (!lol_provider_->is_running()) {
					lol_provider_->start();
				}
			} else {
				if (lol_provider_->is_running()) {
					lol_provider_->stop();
				}
			}
		}
	}

	notify_status_changed();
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

	if (!cfg.smart_clips_enabled || test_mode_) return;

	if (session.has_active_game()) {
		std::string name = session.identity.game_name;
		if (name == "Counter-Strike 2" && cfg.smart_cs2_enabled) {
			if (cs2_provider_ && !cs2_provider_->is_running()) {
				cs2_provider_->start();
			}
			// SC-01: rewrite the cfg when port/token differ (e.g. old file with an empty token)
			if (!CS2GameEventProvider::is_gsi_config_current(effective_cs2_gsi_port(), ensure_cs2_gsi_token())) {
				CS2GameEventProvider::install_gsi_config(effective_cs2_gsi_port(), ensure_cs2_gsi_token());
			}
		} else if (name == "League of Legends" && cfg.smart_lol_enabled) {
			if (lol_provider_ && !lol_provider_->is_running()) {
				lol_provider_->start();
			}
		}
	}

	// SC-04: stop polling the Live Client API as soon as the match ends (or when another
	// game is detected). The LoL client alone does not start the provider.
	if (lol_provider_ && !lol_session && lol_provider_->is_running()) {
		lol_provider_->stop();
	}

	notify_status_changed();
}

void SmartClipManager::handle_game_event(const GameEvent &event)
{
	const auto &cfg = Config::instance().data();
	if (!cfg.smart_clips_enabled && !test_mode_) {
		return;
	}

	if (event.game_name == "Counter-Strike 2" && !cfg.smart_cs2_enabled && !test_mode_) {
		return;
	}

	if (event.game_name == "League of Legends" && !cfg.smart_lol_enabled && !test_mode_) {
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

std::string SmartClipManager::cs2_status() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return cs2_provider_ ? cs2_provider_->status_message() : core_text("PlayTape.Smart.Off", "Wyłączone");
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

bool SmartClipManager::is_lol_connected() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lol_provider_ ? lol_provider_->is_connected() : false;
}

std::string SmartClipManager::lol_status() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lol_provider_ ? lol_provider_->status_message() : core_text("PlayTape.Smart.Off", "Wyłączone");
}

std::string SmartClipManager::combined_telemetry_status() const
{
	const auto &cfg = Config::instance().data();
	if (!cfg.smart_clips_enabled) {
		return core_text("PlayTape.Smart.StatusOff", "Smart Clips: Wyłączone");
	}

	if (is_cs2_connected()) {
		return core_text("PlayTape.Smart.StatusCs2", "Smart Clips: Połączono z CS2 GSI • Oczekiwanie na zdarzenia");
	}

	if (is_lol_connected()) {
		return core_text("PlayTape.Smart.StatusLol", "Smart Clips: Połączono z Riot Live Client API • Oczekiwanie na zdarzenia");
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
