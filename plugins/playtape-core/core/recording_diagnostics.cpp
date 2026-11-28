#include "recording_diagnostics.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "game_profile_manager.hpp"
#include "config.hpp"

#ifdef _WIN32
#include <windows.h>
#endif
#include <filesystem>

namespace playtape::core {

RecordingDiagnosticsService &RecordingDiagnosticsService::instance()
{
	static RecordingDiagnosticsService s_instance;
	return s_instance;
}

double RecordingDiagnosticsService::get_free_disk_space_gb(const std::string &path)
{
	if (path.empty()) {
		return 0.0;
	}

#ifdef _WIN32
	ULARGE_INTEGER free_bytes_available;
	ULARGE_INTEGER total_bytes;
	ULARGE_INTEGER total_free_bytes;

	std::wstring wpath = to_path(path).wstring();
	if (GetDiskFreeSpaceExW(wpath.c_str(), &free_bytes_available, &total_bytes, &total_free_bytes)) {
		double bytes = static_cast<double>(free_bytes_available.QuadPart);
		return bytes / (1024.0 * 1024.0 * 1024.0);
	}
#endif

	std::error_code ec;
	auto space = std::filesystem::space(to_path(path), ec);
	if (!ec) {
		double bytes = static_cast<double>(space.available);
		return bytes / (1024.0 * 1024.0 * 1024.0);
	}

	return 0.0;
}

UnifiedRecordingDiagnostics RecordingDiagnosticsService::query_current_status() const
{
	if (use_mock_) {
		return mock_status_;
	}

	UnifiedRecordingDiagnostics diag;

	// 1. Game Process
	const auto &session = GameDiscoveryService::instance().current_session();
	diag.game.is_running = session.has_active_game();
	if (diag.game.is_running) {
		diag.game.game_name = session.identity.game_name.empty() ? session.identity.exe_name : session.identity.game_name;
		diag.game.pid = session.identity.pid;
		diag.game.window_title = session.identity.window_title;
		diag.game.is_foreground = (session.state == GameSessionState::GameRunningForeground);

		auto prof = GameProfileManager::instance().find_profile_for_game(session.identity);
		if (prof) {
			diag.game.profile_id = prof->profile_id;
			diag.game.profile_name = prof->game_name;
		}
	}

	// 2. Video Source
	const auto &cap_status = CaptureStateManager::instance().status();
	diag.source.method = cap_status.method;
	diag.source.source_name = cap_status.source_name;
	diag.source.is_hooked = cap_status.is_hooked;
	diag.source.has_active_frames = cap_status.has_active_frames;
	diag.source.width = cap_status.width;
	diag.source.height = cap_status.height;
	diag.source.fps = cap_status.fps;
	diag.source.diagnostic_msg = cap_status.diagnostic_message;

	// 3. Composition
	diag.composition.scene_name = cap_status.scene_name.empty() ? "PlayTape-Composer" : cap_status.scene_name;
	diag.composition.scene_items_count = cap_status.is_hooked ? 1 : 0;
	diag.composition.canvas_width = 1920;
	diag.composition.canvas_height = 1080;
	diag.composition.preview_enabled = Config::instance().data().preview_enabled;

	// 4. Replay
	const auto &rc = ReplayController::instance();
	diag.replay.state = rc.state();
	diag.replay.ownership = rc.ownership();
	diag.replay.encoder_name = "AV1 Hardware Encoder (AMF/NVENC/QSV)";
	diag.replay.codec_name = "AV1 / Hybrid MP4";
	diag.replay.buffer_seconds = Config::instance().data().replay_buffer_seconds;
	diag.replay.estimated_bitrate_kbps = 15000;
	// Buffer approx: 15 Mbps * duration / 8
	diag.replay.memory_usage_mb = static_cast<uint64_t>((diag.replay.estimated_bitrate_kbps * diag.replay.buffer_seconds) / (8 * 1024));

	// 5. File Save
	std::string rec_path = Config::instance().data().recordings_path;
	if (rec_path.empty()) {
#ifdef _WIN32
		wchar_t userprofile[MAX_PATH] = {0};
		GetEnvironmentVariableW(L"USERPROFILE", userprofile, MAX_PATH);
		rec_path = to_utf8((to_path(userprofile) / "Videos" / "PlayTape"));
#else
		rec_path = "./Videos/PlayTape";
#endif
	}
	diag.save.target_folder = rec_path;
	diag.save.free_disk_space_gb = get_free_disk_space_gb(rec_path);
	auto last_clip = rc.last_saved_clip();
	diag.save.last_save_time_str = last_clip.timestamp_str;
	diag.save.last_saved_file_path = last_clip.path;
	diag.save.last_save_succeeded = (rc.state() != ReplayState::Error);
	diag.save.errors_count = (rc.state() == ReplayState::Error) ? 1 : 0;

	// 6. Aggregate Health Logic
	// CRITICAL RULE: "Nie pokazuj 'wszystko działa', jeżeli Replay jest aktywny, ale nie ma potwierdzonego obrazu gry."
	bool replay_is_active = (diag.replay.state == ReplayState::Buffering ||
				 diag.replay.state == ReplayState::Starting ||
				 diag.replay.state == ReplayState::Saving);

	if (diag.replay.state == ReplayState::Error) {
		diag.health = HealthLevel::Error;
		diag.status_summary_pl = core_text("PlayTape.Diag.SumEncoderError", "Błąd enkodera lub bufora powtórek!");
		diag.status_summary_en = "Replay buffer or encoder error!";
	} else if (replay_is_active) {
		if (diag.game.is_running && !diag.source.has_active_frames) {
			// Game is detected, replay is running, but frames are NOT confirmed!
			diag.health = HealthLevel::Error;
			diag.status_summary_pl = core_text("PlayTape.Diag.SumNoFrames", "Ostrzeżenie: Bufor powtórek aktywny, ale brak dopływu klatek wideo z gry!");
			diag.status_summary_en = "Warning: Replay buffer active, but no video frame feed from game!";
		} else if (diag.game.is_running && diag.source.has_active_frames) {
			if (diag.save.free_disk_space_gb > 0.0 && diag.save.free_disk_space_gb < 2.0) {
				diag.health = HealthLevel::Warning;
				diag.status_summary_pl = core_text("PlayTape.Diag.SumLowDisk", "Ostrzeżenie: Niski poziom wolnego miejsca na dysku (< 2 GB)!");
				diag.status_summary_en = "Warning: Low disk space for recordings (< 2 GB)!";
			} else {
				diag.health = HealthLevel::Healthy;
				diag.status_summary_pl = core_text("PlayTape.Diag.SumAllGood", "Wszystkie systemy sprawne: gra wykryta, obraz i powtórka aktywne.");
				diag.status_summary_en = "All systems healthy: game detected, video feed and replay active.";
			}
		} else {
			// Replay active in background, waiting for game
			diag.health = HealthLevel::Idle;
			diag.status_summary_pl = core_text("PlayTape.Diag.SumBufferWaiting", "Bufor powtórek aktywny w tle — oczekiwanie na grę.");
			diag.status_summary_en = "Replay buffer standing by in background — waiting for game.";
		}
	} else {
		// Replay idle
		if (diag.game.is_running && !diag.source.has_active_frames) {
			diag.health = HealthLevel::Warning;
			diag.status_summary_pl = core_text("PlayTape.Diag.SumGameDetected", "Gra wykryta — oczekiwanie na podłączenie przechwytywania...");
			diag.status_summary_en = "Game detected — waiting for capture hook...";
		} else if (diag.game.is_running && diag.source.has_active_frames) {
			diag.health = HealthLevel::Idle;
			diag.status_summary_pl = core_text("PlayTape.Diag.SumCapturing", "Gra przechwytywana — bufor powtórek czuwa w gotowości.");
			diag.status_summary_en = "Game captured — replay buffer ready.";
		} else {
			diag.health = HealthLevel::Idle;
			diag.status_summary_pl = core_text("PlayTape.Diag.SumIdle", "Stan gotowości — brak aktywnej gry.");
			diag.status_summary_en = "Ready — no game running.";
		}
	}

	return diag;
}

} // namespace playtape::core
