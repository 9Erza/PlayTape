#include "recording_diagnostics.hpp"
#include "core_text.hpp"
#include "path_utils.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "game_profile_manager.hpp"
#include "config.hpp"
#include "encoder_manager.hpp"
#include <obs.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <filesystem>
#include <string_view>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace playtape::core {

namespace {

struct Summary {
	const char *key;
	const char *pl;
	const char *en;
};

void set_health(UnifiedRecordingDiagnostics &diag, HealthLevel level, const Summary &summary)
{
	diag.health = level;
	diag.status_summary_pl = core_text(summary.key, summary.pl);
	diag.status_summary_en = summary.en;
}

// Never "all healthy" while the replay runs without a confirmed game picture.
void assess_active_replay(UnifiedRecordingDiagnostics &diag)
{
	if (!diag.game.is_running) {
		set_health(diag, HealthLevel::Idle,
			   {"PlayTape.Diag.SumBufferWaiting", "Bufor powtórek aktywny w tle — oczekiwanie na grę.",
			    "Replay buffer standing by in background — waiting for game."});
		return;
	}
	if (!diag.source.has_active_frames) {
		set_health(diag, HealthLevel::Error,
			   {"PlayTape.Diag.SumNoFrames",
			    "Ostrzeżenie: Bufor powtórek aktywny, ale brak dopływu klatek wideo z gry!",
			    "Warning: Replay buffer active, but no video frame feed from game!"});
		return;
	}
	const double free_gb = diag.save.free_disk_space_gb;
	const bool low_disk = free_gb > 0.0 && free_gb < 2.0;
	if (low_disk) {
		set_health(diag, HealthLevel::Warning,
			   {"PlayTape.Diag.SumLowDisk",
			    "Ostrzeżenie: Niski poziom wolnego miejsca na dysku (< 2 GB)!",
			    "Warning: Low disk space for recordings (< 2 GB)!"});
		return;
	}
	set_health(diag, HealthLevel::Healthy,
		   {"PlayTape.Diag.SumAllGood", "Wszystkie systemy sprawne: gra wykryta, obraz i powtórka aktywne.",
		    "All systems healthy: game detected, video feed and replay active."});
}

void assess_idle_replay(UnifiedRecordingDiagnostics &diag)
{
	if (!diag.game.is_running) {
		set_health(diag, HealthLevel::Idle,
			   {"PlayTape.Diag.SumIdle", "Stan gotowości — brak aktywnej gry.", "Ready — no game running."});
		return;
	}
	if (!diag.source.has_active_frames) {
		set_health(diag, HealthLevel::Warning,
			   {"PlayTape.Diag.SumGameDetected",
			    "Gra wykryta — oczekiwanie na podłączenie przechwytywania...",
			    "Game detected — waiting for capture hook..."});
		return;
	}
	set_health(diag, HealthLevel::Idle,
		   {"PlayTape.Diag.SumCapturing", "Gra przechwytywana — bufor powtórek czuwa w gotowości.",
		    "Game captured — replay buffer ready."});
}

void fill_game(GameProcessDiagnostics &game)
{
	const auto &session = GameDiscoveryService::instance().current_session();
	game.is_running = session.has_active_game();
	if (!game.is_running) {
		return;
	}
	const auto &identity = session.identity;
	game.game_name = identity.game_name.empty() ? identity.exe_name : identity.game_name;
	game.pid = identity.pid;
	game.window_title = identity.window_title;
	game.is_foreground = session.state == GameSessionState::GameRunningForeground;
	if (const auto profile = GameProfileManager::instance().find_profile_for_game(identity)) {
		game.profile_id = profile->profile_id;
		game.profile_name = profile->game_name;
	}
}

// The canvas OBS is really rendering; the defaults stay when OBS is not running (tests).
void fill_canvas(CompositionDiagnostics &composition)
{
	obs_video_info video;
	if (!obs_initialized() || !obs_get_video_info(&video)) {
		return;
	}
	composition.canvas_width = video.base_width;
	composition.canvas_height = video.base_height;
	if (video.fps_den > 0) {
		composition.fps = video.fps_num / video.fps_den;
	}
}

void fill_source_and_composition(UnifiedRecordingDiagnostics &diag)
{
	const auto &status = CaptureStateManager::instance().status();
	diag.source.method = status.method;
	diag.source.source_name = status.source_name;
	diag.source.is_hooked = status.is_hooked;
	diag.source.has_active_frames = status.has_active_frames;
	diag.source.width = status.width;
	diag.source.height = status.height;
	diag.source.fps = status.fps;
	diag.source.diagnostic_msg = status.diagnostic_message;

	diag.composition.scene_name = status.scene_name.empty() ? "PlayTape-Composer" : status.scene_name;
	diag.composition.scene_items_count = status.is_hooked ? 1 : 0;
	diag.composition.preview_enabled = Config::instance().data().preview_enabled;
	fill_canvas(diag.composition);
}

uint64_t replay_memory_limit_mb()
{
	config_t *profile = obs_initialized() ? obs_frontend_get_profile_config() : nullptr;
	if (!profile) {
		return 0;
	}
	const char *mode = config_get_string(profile, "Output", "Mode");
	const bool advanced = mode && std::string_view(mode) == "Advanced";
	return config_get_uint(profile, advanced ? "AdvOut" : "SimpleOutput", "RecRBSize");
}

void fill_replay(ReplayDiagnostics &replay)
{
	const auto &controller = ReplayController::instance();
	replay.state = controller.state();
	replay.ownership = controller.ownership();
	if (const auto encoder = EncoderManager::instance().current_recording_encoder()) {
		replay.encoder_name = encoder->display_name;
	}
	replay.buffer_seconds = Config::instance().data().replay_buffer_seconds;
	replay.memory_limit_mb = replay_memory_limit_mb();
}

void fill_save(FileSaveDiagnostics &save)
{
	const auto &controller = ReplayController::instance();
	save.target_folder = RecordingDiagnosticsService::recordings_folder();
	save.free_disk_space_gb = RecordingDiagnosticsService::get_free_disk_space_gb(save.target_folder);
	const auto last_clip = controller.last_saved_clip();
	save.last_save_time_str = last_clip.timestamp_str;
	save.last_saved_file_path = last_clip.path;
	save.last_save_succeeded = controller.state() != ReplayState::Error;
	save.errors_count = save.last_save_succeeded ? 0 : 1;
}

} // namespace

RecordingDiagnosticsService &RecordingDiagnosticsService::instance()
{
	static RecordingDiagnosticsService s_instance;
	return s_instance;
}

std::string RecordingDiagnosticsService::recordings_folder()
{
	std::string folder = Config::instance().data().recordings_path;
	if (!folder.empty()) {
		return folder;
	}
#ifdef _WIN32
	wchar_t user_profile[MAX_PATH] = {0};
	GetEnvironmentVariableW(L"USERPROFILE", user_profile, MAX_PATH);
	return to_utf8(to_path(user_profile) / "Videos" / "PlayTape");
#else
	return "./Videos/PlayTape";
#endif
}

double RecordingDiagnosticsService::get_free_disk_space_gb(const std::string &path)
{
	if (path.empty()) {
		return 0.0;
	}

	// 0.0 means unknown (e.g. the drive is not connected).
	std::error_code ec;
	const auto space = std::filesystem::space(closest_existing(to_path(path)), ec);
	return ec ? 0.0 : static_cast<double>(space.available) / (1024.0 * 1024.0 * 1024.0);
}

UnifiedRecordingDiagnostics RecordingDiagnosticsService::query_current_status() const
{
	if (use_mock_) {
		return mock_status_;
	}

	UnifiedRecordingDiagnostics diag;
	fill_game(diag.game);
	fill_source_and_composition(diag);
	fill_replay(diag.replay);
	fill_save(diag.save);
	assess_health(diag);
	return diag;
}

void RecordingDiagnosticsService::assess_health(UnifiedRecordingDiagnostics &diag)
{
	const ReplayState state = diag.replay.state;
	if (state == ReplayState::Error) {
		set_health(diag, HealthLevel::Error,
			   {"PlayTape.Diag.SumEncoderError", "Błąd enkodera lub bufora powtórek!",
			    "Replay buffer or encoder error!"});
		return;
	}
	const bool replay_is_active = state == ReplayState::Buffering || state == ReplayState::Starting ||
				      state == ReplayState::Saving;
	if (replay_is_active) {
		assess_active_replay(diag);
	} else {
		assess_idle_replay(diag);
	}
}

} // namespace playtape::core
