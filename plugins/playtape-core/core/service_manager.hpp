#pragma once

#include <chrono>
#include <string>

namespace playtape {

class GameDiscoveryService;
class ReplayController;
namespace core {
class GameProfileManager;
class CaptureStateManager;
class AudioManager;
class HotkeyManager;
class ClipIndexManager;
class DiagnosticsService;
class RecordingDiagnosticsService;
class CrashRecoveryManager;
class PlayTapeUpdateManager;
class SmartClipManager;
}

class ServiceManager {
public:
	static ServiceManager &instance();

	bool initialize();
	void shutdown();

	bool is_initialized() const { return initialized_; }
	int64_t uptime_seconds() const;
	std::string uptime_formatted() const;

	GameDiscoveryService &discovery_service();
	ReplayController &replay_controller();
	core::GameProfileManager &profile_manager();
	core::CaptureStateManager &capture_manager();
	core::AudioManager &audio_manager();
	core::HotkeyManager &hotkey_manager();
	core::ClipIndexManager &clip_index_manager();
	core::DiagnosticsService &diagnostics_service();
	core::RecordingDiagnosticsService &recording_diagnostics();
	core::CrashRecoveryManager &crash_recovery_manager();
	core::PlayTapeUpdateManager &update_manager();
	core::SmartClipManager &smart_clip_manager();

private:
	ServiceManager() = default;
	~ServiceManager() = default;

	bool initialized_ = false;
	std::chrono::steady_clock::time_point start_time_;
};

} // namespace playtape
