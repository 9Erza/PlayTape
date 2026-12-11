// ReplayController: what OBS is configured to do - replay buffer output, capture source in the
// current scene, buffer length - and the video/outputs reset that settings changes need.
#include "replay_controller.hpp"
#include "replay_decisions.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "obs_profile_migration.hpp"
#include "recording_profile.hpp"

#include <QCoreApplication>
#include <QMetaObject>
#include <QWidget>

#include <util/config-file.h>

#include <algorithm>
#include <string_view>

namespace playtape {

namespace {

constexpr uint32_t kMinBufferSeconds = 5;
constexpr uint32_t kMaxBufferSeconds = 3600;

struct SceneInspectContext {
	CaptureSourceStatus status = CaptureSourceStatus::Missing;
	bool has_visible_sources = false;
};

// Visible items only; a Game Capture source is the best match, so enumeration stops there.
bool inspect_scene_item_cb(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
	auto *ctx = static_cast<SceneInspectContext *>(param);
	if (!item || !obs_sceneitem_visible(item)) {
		return true;
	}
	obs_source_t *source = obs_sceneitem_get_source(item);
	if (!source) {
		return true;
	}
	ctx->has_visible_sources = true;
	if (const char *id = obs_source_get_id(source)) {
		ctx->status = fold_capture_source(ctx->status, id);
	}
	return ctx->status != CaptureSourceStatus::ReadyGameCapture;
}

// R-05: normalize pre-PlayTape OBS profile values once; afterwards they are user settings.
void migrate_obs_defaults_once()
{
	if (Config::instance().data().migrated_obs_defaults_v1) {
		return;
	}
	config_t *cfg = obs_frontend_get_profile_config();
	if (!cfg) {
		return;
	}
	if (core::migrate_obs_profile_defaults_v1(cfg)) {
		config_save_safe(cfg, "tmp", nullptr);
		Logger::info("ReplayController: migrated OBS profile defaults (v1).");
	}
	Config::instance().data().migrated_obs_defaults_v1 = true;
	Config::instance().save();
}

void read_replay_buffer_output(ReplayDiagnostics &diagnostics)
{
	obs_frontend_ensure_replay_buffer_output();
	obs_output_t *output = obs_frontend_get_replay_buffer_output();
	diagnostics.obs_replay_buffer_configured = output != nullptr;
	diagnostics.obs_configured_duration_sec = 0;
	if (!output) {
		return;
	}
	if (obs_data_t *settings = obs_output_get_settings(output)) {
		diagnostics.obs_configured_duration_sec = static_cast<uint32_t>(obs_data_get_int(settings, "max_time_sec"));
		obs_data_release(settings);
	}
	obs_output_release(output);
}

uint32_t non_zero_or(uint64_t value, uint32_t fallback)
{
	return value ? static_cast<uint32_t>(value) : fallback;
}

bool records_with_stream_quality(config_t *cfg)
{
	const char *quality = config_get_string(cfg, "SimpleOutput", "RecQuality");
	return quality && std::string_view(quality) == "Stream";
}

uint32_t recommended_memory_mb(config_t *cfg, uint32_t seconds)
{
	const uint32_t width = non_zero_or(config_get_uint(cfg, "Video", "OutputCX"), 1920);
	const uint32_t height = non_zero_or(config_get_uint(cfg, "Video", "OutputCY"), 1080);
	const uint32_t fps = non_zero_or(config_get_uint(cfg, "Video", "FPSNum"), 60);
	const bool cbr = records_with_stream_quality(cfg);
	const uint32_t bitrate = static_cast<uint32_t>(config_get_uint(cfg, "SimpleOutput", "VBitrate"));
	return core::RecordingProfileService::calculate_recommended_replay_memory_mb(
		seconds, cbr ? bitrate : 0, cbr ? core::RateControlMode::CBR : core::RateControlMode::CQP, width, height, fps);
}

// Runs on the main (UI) thread: OBS config and outputs must not be touched anywhere else.
void write_buffer_length_on_main(uint32_t seconds)
{
	config_t *cfg = obs_frontend_get_profile_config();
	if (!cfg) {
		Logger::warning("ReplayController: no OBS profile config, cannot apply buffer length.");
		return;
	}
	const uint32_t memory_mb = recommended_memory_mb(cfg, seconds);
	for (const char *section : {"SimpleOutput", "AdvOut"}) {
		config_set_uint(cfg, section, "RecRBTime", seconds);
		config_set_uint(cfg, section, "RecRBSize", memory_mb);
	}
	config_save(cfg);

	if (QWidget *main_window = static_cast<QWidget *>(obs_frontend_get_main_window())) {
		QMetaObject::invokeMethod(main_window, "ResetOutputs");
	}
	Logger::info("ReplayController: applied replay buffer length " + std::to_string(seconds) + "s (" +
		     std::to_string(memory_mb) + " MB).");
}

} // namespace

// R-06: ResetVideo recreates the video thread with the new resolution/FPS. It must only run when
// no output is active; ResetOutputs is safe after the replay buffer stopped.
void ReplayController::reset_video_and_outputs()
{
	if (!obs_initialized()) {
		return;
	}
	QWidget *main_window = static_cast<QWidget *>(obs_frontend_get_main_window());
	if (!main_window) {
		return;
	}
	const bool outputs_active = obs_frontend_streaming_active() || obs_frontend_recording_active();
	if (!outputs_active) {
		QMetaObject::invokeMethod(main_window, "ResetVideo");
	} else {
		Logger::warning("ReplayController: recording/streaming active, skipping ResetVideo after settings change.");
	}
	QMetaObject::invokeMethod(main_window, "ResetOutputs");
}

void ReplayController::refresh_obs_configuration()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	diagnostics_.clear_errors();

	if (test_mode_) {
		diagnostics_.obs_replay_buffer_configured = true;
		diagnostics_.obs_configured_duration_sec = Config::instance().data().replay_buffer_seconds;
	} else {
		migrate_obs_defaults_once();
		read_replay_buffer_output(diagnostics_);
	}
	check_current_scene_capture_source();
}

CaptureSourceStatus ReplayController::check_current_scene_capture_source()
{
	if (test_mode_) {
		diagnostics_.capture_status = CaptureSourceStatus::ReadyGameCapture;
		return CaptureSourceStatus::ReadyGameCapture;
	}

	obs_source_t *scene_source = obs_frontend_get_current_scene();
	if (!scene_source) {
		diagnostics_.capture_status = CaptureSourceStatus::NoScene;
		return CaptureSourceStatus::NoScene;
	}

	SceneInspectContext ctx;
	if (obs_scene_t *scene = obs_scene_from_source(scene_source)) {
		obs_scene_enum_items(scene, inspect_scene_item_cb, &ctx);
	}
	obs_source_release(scene_source);

	diagnostics_.capture_status = ctx.status;
	return ctx.status;
}

uint32_t ReplayController::clamp_buffer_length(uint32_t seconds)
{
	return std::clamp<uint32_t>(seconds, kMinBufferSeconds, kMaxBufferSeconds);
}

uint32_t ReplayController::deferred_buffer_length() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return deferred_buffer_length_;
}

uint32_t ReplayController::last_applied_buffer_length() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return last_applied_buffer_length_;
}

ReplayController::BufferLengthResult ReplayController::apply_buffer_length(uint32_t seconds)
{
	seconds = clamp_buffer_length(seconds);

	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (is_buffer_busy(state_)) {
		deferred_buffer_length_ = seconds;
		Logger::info("ReplayController: Replay buffer is active, deferring length change to " +
			     std::to_string(seconds) + "s until it stops.");
		return BufferLengthResult::Deferred;
	}

	deferred_buffer_length_ = 0;
	write_buffer_length_to_obs(seconds);
	return BufferLengthResult::Applied;
}

void ReplayController::write_buffer_length_to_obs(uint32_t seconds)
{
	last_applied_buffer_length_ = seconds;
	if (test_mode_) {
		return;
	}
	// Callers may be on a discovery / hotkey thread.
	QMetaObject::invokeMethod(qApp, [seconds]() { write_buffer_length_on_main(seconds); }, Qt::QueuedConnection);
}

} // namespace playtape
