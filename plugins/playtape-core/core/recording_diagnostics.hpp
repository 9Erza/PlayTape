#pragma once

#include "capture_state_manager.hpp"
#include "replay_models.hpp"
#include <string>
#include <cstdint>

namespace playtape::core {

enum class HealthLevel {
	Healthy = 0,   // All operational: game detected, frames flowing, replay active
	Idle = 1,      // System ready, waiting for game or user action
	Warning = 2,   // Degraded: e.g. low disk space or temporary background state
	Error = 3      // Problem: Replay active but NO video frames, encoder error, etc.
};

inline const char *health_level_to_string(HealthLevel level)
{
	switch (level) {
	case HealthLevel::Healthy:
		return "HEALTHY";
	case HealthLevel::Idle:
		return "IDLE";
	case HealthLevel::Warning:
		return "WARNING";
	case HealthLevel::Error:
		return "ERROR";
	default:
		return "UNKNOWN";
	}
}

struct GameProcessDiagnostics {
	bool is_running = false;
	std::string game_name;
	uint32_t pid = 0;
	std::string profile_id;
	std::string profile_name;
	std::string window_title;
	bool is_foreground = false;
};

struct VideoSourceDiagnostics {
	CaptureMethod method = CaptureMethod::WindowCapture;
	std::string source_name;
	bool is_hooked = false;
	bool has_active_frames = false;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t fps = 60;
	std::string diagnostic_msg;
};

struct CompositionDiagnostics {
	std::string scene_name;
	size_t scene_items_count = 0;
	uint32_t canvas_width = 1920;
	uint32_t canvas_height = 1080;
	uint32_t fps = 60;
	bool preview_enabled = true;
};

struct ReplayDiagnostics {
	ReplayState state = ReplayState::Idle;
	ReplayOwnership ownership = ReplayOwnership::None;
	std::string encoder_name;
	uint32_t buffer_seconds = 60;
	uint64_t memory_limit_mb = 0; // RecRBSize of the active profile; 0 = unknown
};

struct FileSaveDiagnostics {
	std::string last_save_time_str;
	std::string last_saved_file_path;
	bool last_save_succeeded = true;
	std::string last_error_message;
	uint32_t total_saved_clips = 0;
	uint32_t errors_count = 0;
	std::string target_folder;
	double free_disk_space_gb = 0.0;
};

struct UnifiedRecordingDiagnostics {
	HealthLevel health = HealthLevel::Idle;
	std::string status_summary_pl;
	std::string status_summary_en;

	GameProcessDiagnostics game;
	VideoSourceDiagnostics source;
	CompositionDiagnostics composition;
	ReplayDiagnostics replay;
	FileSaveDiagnostics save;
};

class RecordingDiagnosticsService {
public:
	static RecordingDiagnosticsService &instance();

	UnifiedRecordingDiagnostics query_current_status() const;

	// Sets health and both summaries from the other fields.
	static void assess_health(UnifiedRecordingDiagnostics &diag);

	// The folder clips are saved to (the default when none is set).
	static std::string recordings_folder();

	// Helper to calculate free disk space for a given directory in GB
	static double get_free_disk_space_gb(const std::string &path);

	// Test overrides
	void set_test_mode(bool test) { test_mode_ = test; }
	void set_mock_status(const UnifiedRecordingDiagnostics &status)
	{
		mock_status_ = status;
		use_mock_ = true;
	}
	void clear_mock() { use_mock_ = false; }

private:
	RecordingDiagnosticsService() = default;
	~RecordingDiagnosticsService() = default;
	RecordingDiagnosticsService(const RecordingDiagnosticsService &) = delete;
	RecordingDiagnosticsService &operator=(const RecordingDiagnosticsService &) = delete;

	bool test_mode_ = false;
	bool use_mock_ = false;
	UnifiedRecordingDiagnostics mock_status_;
};

} // namespace playtape::core
