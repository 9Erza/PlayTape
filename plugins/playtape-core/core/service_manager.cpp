#include "service_manager.hpp"
#include "notification_manager.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "game_profile_manager.hpp"
#include "capture_state_manager.hpp"
#include "audio_manager.hpp"
#include "hotkey_manager.hpp"
#include "clip_index_manager.hpp"
#include "diagnostics_service.hpp"
#include "recording_diagnostics.hpp"
#include "crash_recovery_manager.hpp"
#include "update_manager.hpp"
#include "smart_clip_manager.hpp"
#include "ui_tour_fixture.hpp"
#include "main_thread.hpp"

#include <QCoreApplication>

#include <cstdio>

namespace playtape {

ServiceManager &ServiceManager::instance()
{
	static ServiceManager s_instance;
	return s_instance;
}

GameDiscoveryService &ServiceManager::discovery_service()
{
	return GameDiscoveryService::instance();
}

ReplayController &ServiceManager::replay_controller()
{
	return ReplayController::instance();
}

core::GameProfileManager &ServiceManager::profile_manager()
{
	return core::GameProfileManager::instance();
}

core::CaptureStateManager &ServiceManager::capture_manager()
{
	return core::CaptureStateManager::instance();
}

core::AudioManager &ServiceManager::audio_manager()
{
	return core::AudioManager::instance();
}

core::HotkeyManager &ServiceManager::hotkey_manager()
{
	return core::HotkeyManager::instance();
}

core::ClipIndexManager &ServiceManager::clip_index_manager()
{
	return core::ClipIndexManager::instance();
}

core::DiagnosticsService &ServiceManager::diagnostics_service()
{
	return core::DiagnosticsService::instance();
}

core::RecordingDiagnosticsService &ServiceManager::recording_diagnostics()
{
	return core::RecordingDiagnosticsService::instance();
}

core::CrashRecoveryManager &ServiceManager::crash_recovery_manager()
{
	return core::CrashRecoveryManager::instance();
}

core::PlayTapeUpdateManager &ServiceManager::update_manager()
{
	return core::PlayTapeUpdateManager::instance();
}

core::SmartClipManager &ServiceManager::smart_clip_manager()
{
	return core::SmartClipManager::instance();
}

bool ServiceManager::initialize()
{
	if (initialized_) {
		Logger::warning("ServiceManager already initialized.");
		return true;
	}

	core::DiagnosticsService::instance().initialize();
	core::CrashRecoveryManager::instance().initialize();
	core::PlayTapeUpdateManager::instance().initialize();

	Logger::info("Initializing PlayTape Core Services...");
	Config::instance().load();

	core::GameProfileManager::instance().initialize();
	core::CaptureStateManager::instance().initialize();
	core::AudioManager::instance().initialize();
	core::HotkeyManager::instance().initialize();
	// DEV-04: the UI tour runs while the owner may be playing; it must never attach to their game.
	const bool ui_tour = QCoreApplication::instance() && QCoreApplication::arguments().contains("--ui-tour");
	// UI-02: the tour keeps its clip index, thumbnails and sample clips in its own temp folder.
	const QString tour_root = core::UiTourFixture::folder_for_this_process();
	if (ui_tour && core::UiTourFixture::activate(tour_root)) {
		core::ClipIndexManager::instance().initialize(tour_root.toStdString());
	} else {
		core::ClipIndexManager::instance().initialize();
	}

	if (ui_tour) {
		Logger::info("UI tour: game discovery is off.");
	} else if (Config::instance().data().game_discovery_enabled) {
		GameDiscoveryService::instance().initialize();
	}

	ReplayController::instance().initialize();
	core::SmartClipManager::instance().initialize();

	// Connect session events from GameDiscoveryService to CaptureStateManager & AudioManager & Diagnostics
	GameDiscoveryService::instance().add_session_listener(
		this, [](const GameSessionInfo &session) {
			core::CaptureStateManager::instance().handle_game_session_changed(session);
			core::SmartClipManager::instance().handle_game_session_changed(session);

			if (session.has_active_game()) {
				core::NotificationManager::instance().session_started(session.identity.game_name);
				// R-08: queued, so a profile's buffer length is already written to the OBS config.
				core::post_to_main([pid = session.identity.pid, created = session.identity.creation_time]() {
					core::NotificationManager::instance().check_session_disk_space(pid, created);
				});
				core::DiagnosticsService::instance().info("GameDiscovery", "GameActive",
									  session.identity.game_name + " (PID " + std::to_string(session.identity.pid) + ")");
				auto prof = core::GameProfileManager::instance().find_profile_for_game(session.identity);
				if (!prof) {
					prof = core::GameProfileManager::instance().active_profile();
				}
				if (prof) {
					core::AudioManager::instance().update_game_audio(session.identity, *prof);
				}
			} else if (session.state == GameSessionState::GameExited || session.state == GameSessionState::NotRunning) {
				core::DiagnosticsService::instance().info("GameDiscovery", "GameExited",
									  session.identity.game_name);
				if (session.state == GameSessionState::GameExited) {
					core::NotificationManager::instance().session_ended(session.identity.game_name,
											    session.duration_seconds());
				}
				core::AudioManager::instance().clear_game_audio();
			}
		});

	// Connect profile events to CaptureStateManager & AudioManager
	core::GameProfileManager::instance().add_profile_listener(
		this, [](const core::GameProfile &profile) {
			core::DiagnosticsService::instance().info("ProfileManager", "ProfileSwitched", profile.game_name);
			core::CaptureStateManager::instance().handle_profile_changed(profile);
			core::AudioManager::instance().set_game_audio_volume(profile.game_audio_volume);
			core::AudioManager::instance().set_game_audio_muted(profile.game_audio_muted);
			if (profile.mic_enabled_override) {
				core::AudioManager::instance().set_mic_enabled(profile.mic_enabled);
				if (profile.mic_volume_override >= 0.0f) {
					core::AudioManager::instance().set_mic_volume(profile.mic_volume_override);
				}
			}
		});

	start_time_ = std::chrono::steady_clock::now();
	initialized_ = true;
	Logger::info("PlayTape Core Services initialized successfully.");
	core::DiagnosticsService::instance().info("ServiceManager", "StartupComplete",
						  "All PlayTape core services initialized successfully.");
	return true;
}

void ServiceManager::shutdown()
{
	if (!initialized_) {
		return;
	}

	Logger::info("Shutting down PlayTape Core Services...");
	Config::instance().flush(); // A-02: write a pending debounced settings save
	core::GameProfileManager::instance().remove_profile_listener(this);
	GameDiscoveryService::instance().remove_session_listener(this);

	core::SmartClipManager::instance().shutdown();
	core::HotkeyManager::instance().shutdown();
	core::ClipIndexManager::instance().shutdown();
	core::UiTourFixture::deactivate_and_remove(); // UI-02: after the index was saved into it
	ReplayController::instance().shutdown();
	core::AudioManager::instance().shutdown();
	core::CaptureStateManager::instance().shutdown();
	GameDiscoveryService::instance().shutdown();
	core::GameProfileManager::instance().teardown();
	Config::instance().save();

	core::CrashRecoveryManager::instance().shutdown_cleanly();
	core::DiagnosticsService::instance().shutdown();

	initialized_ = false;
	Logger::info("PlayTape Core Services shut down cleanly.");
}

int64_t ServiceManager::uptime_seconds() const
{
	if (!initialized_) {
		return 0;
	}
	auto now = std::chrono::steady_clock::now();
	return std::chrono::duration_cast<std::chrono::seconds>(now - start_time_).count();
}

std::string ServiceManager::uptime_formatted() const
{
	int64_t total = uptime_seconds();
	int64_t hours = total / 3600;
	int64_t minutes = (total % 3600) / 60;
	int64_t seconds = total % 60;

	char buffer[32];
	std::snprintf(buffer, sizeof(buffer), "%02lld:%02lld:%02lld", hours, minutes, seconds);
	return std::string(buffer);
}

} // namespace playtape
