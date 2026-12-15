#include "recording_profile.hpp"
#include "encoder_manager.hpp"
#include "logger.hpp"
#include <util/config-file.h>

#include <optional>
#include <string_view>

namespace playtape::core {

namespace {

struct ProfileValue {
	const char *section;
	const char *key;
	std::string value;
	std::optional<std::string> previous = {};
};
using ProfileValues = std::vector<ProfileValue>;

void add_video_values(ProfileValues &values, const RecordingSettings &settings, const RecordingProfileChanges &changes)
{
	if (changes.base_dimensions) {
		values.push_back({"Video", "BaseCX", std::to_string(logic::make_even(settings.base_width))});
		values.push_back({"Video", "BaseCY", std::to_string(logic::make_even(settings.base_height))});
	}
	if (changes.output_dimensions) {
		values.push_back({"Video", "OutputCX", std::to_string(logic::make_even(settings.output_width))});
		values.push_back({"Video", "OutputCY", std::to_string(logic::make_even(settings.output_height))});
	}
	if (changes.fps) {
		values.push_back({"Video", "FPSType", "1"});
		values.push_back({"Video", "FPSInt", std::to_string(settings.fps)});
		values.push_back({"Video", "FPSCommon", std::to_string(settings.fps)});
	}
	if (changes.scale) {
		values.push_back({"Video", "ScaleType", settings.scale_type});
	}
}

// The replay buffer's memory limit follows anything that changes the stream size.
bool changes_replay_size(const RecordingProfileChanges &changes)
{
	return changes.output_dimensions || changes.fps || changes.encoder || changes.rate_control || changes.bitrate;
}

// CBR recording reuses the stream encoder settings, so it needs the encoder there too.
void add_encoder_values(ProfileValues &values, const std::string &encoder_id, bool cbr)
{
	values.push_back({"SimpleOutput", "RecEncoder", encoder_id});
	if (cbr) {
		values.push_back({"SimpleOutput", "StreamEncoder", encoder_id});
	}
}

void add_simple_output_values(ProfileValues &values, const RecordingSettings &settings,
			      const RecordingProfileChanges &changes)
{
	const bool cbr = settings.rate_control == RateControlMode::CBR;
	if (changes.encoder) {
		add_encoder_values(values, settings.encoder_id, cbr);
	}
	if (changes.rate_control) {
		values.push_back({"SimpleOutput", "RecQuality", cbr ? "Stream" : "HQ"});
	}
	const bool bitrate_matters = changes.bitrate || changes.rate_control;
	if (cbr && bitrate_matters) {
		values.push_back({"SimpleOutput", "VBitrate", std::to_string(settings.target_bitrate_kbps)});
	}
}

bool uses_advanced_output(config_t *profile)
{
	const char *mode = config_get_string(profile, "Output", "Mode");
	return mode && std::string_view(mode) == "Advanced";
}

ProfileValues planned_values(config_t *profile, const RecordingSettings &settings,
			     const RecordingProfileChanges &changes)
{
	ProfileValues values;
	add_video_values(values, settings, changes);
	if (!uses_advanced_output(profile)) {
		add_simple_output_values(values, settings, changes);
		if (!values.empty() && changes_replay_size(changes)) {
			values.push_back({"SimpleOutput", "RecRBSize", std::to_string(settings.replay_memory_mb)});
		}
	} else if (changes.encoder && !settings.advanced_encoder_id.empty()) {
		values.push_back({"AdvOut", "RecEncoder", settings.advanced_encoder_id});
	}
	return values;
}

void set_values(config_t *profile, ProfileValues &values)
{
	for (auto &entry : values) {
		if (config_has_user_value(profile, entry.section, entry.key)) {
			entry.previous = config_get_string(profile, entry.section, entry.key);
		}
		config_set_string(profile, entry.section, entry.key, entry.value.c_str());
	}
}

void restore_values(config_t *profile, const ProfileValues &values)
{
	for (const auto &entry : values) {
		if (entry.previous) {
			config_set_string(profile, entry.section, entry.key, entry.previous->c_str());
		} else {
			config_remove_value(profile, entry.section, entry.key);
		}
	}
}

std::string recommended_encoder_id()
{
	const auto best = EncoderManager::instance().best_recommended_encoder();
	return best ? best->simple_name : std::string{};
}

} // namespace

RecordingSettings RecordingProfileService::get_recommended_settings()
{
	RecordingSettings s;
	DisplayInfo primary = get_primary_display();

	s.monitor_id = primary.id;
	s.base_width = primary.width;
	s.base_height = primary.height;

	// P0-5: Native display resolution as default (AUTO / NATIVE MODE)
	// Output resolution matches native resolution of selected screen (e.g. 2560x1440 for 1440p, 1920x1080 for 1080p)
	s.output_width = primary.width;
	s.output_height = primary.height;

	s.fps = 60;
	s.codec = VideoCodec::H264; // DEC-1: default H.264 for maximum player compatibility
	s.rate_control = RateControlMode::CQP;
	s.quality_cqp = 22;
	s.target_bitrate_kbps = logic::calculate_cbr_bitrate_kbps(s.output_width, s.output_height, s.fps, s.codec);
	s.keyframe_interval_sec = 2;
	s.preset = EncoderPreset::Quality;
	s.replay_duration_sec = 60;
	s.replay_memory_mb = logic::calculate_recommended_replay_memory_mb(
		s.replay_duration_sec, s.target_bitrate_kbps, s.rate_control,
		s.output_width, s.output_height, s.fps, s.codec);

	s.encoder_id = recommended_encoder_id();

	return s;
}

bool RecordingProfileService::save_settings(config_t *profile, const RecordingSettings &settings,
					    const RecordingProfileChanges &changes)
{
	if (!profile) {
		return false;
	}
	ProfileValues values = planned_values(profile, settings, changes);
	if (values.empty()) {
		return true;
	}
	set_values(profile, values);
	if (config_save_safe(profile, "playtape-tmp", nullptr) == CONFIG_SUCCESS) {
		return true;
	}
	restore_values(profile, values);
	Logger::error("PlayTape: could not save recording settings to the active OBS profile.");
	return false;
}

} // namespace playtape::core
