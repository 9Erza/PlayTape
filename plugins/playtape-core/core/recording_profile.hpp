#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

#include "playtape/logic/recording_math.hpp"

struct config_data;

namespace playtape::core {

using logic::VideoCodec;

inline const char *video_codec_to_string(VideoCodec codec)
{
	switch (codec) {
	case VideoCodec::AV1: return "av1";
	case VideoCodec::HEVC: return "hevc";
	case VideoCodec::H264: return "h264";
	default: return "av1";
	}
}

inline VideoCodec video_codec_from_string(const std::string &str)
{
	if (str == "hevc" || str == "h265" || str == "h.265" || str == "amd_hevc" || str == "nvenc_hevc" || str == "qsv_hevc") {
		return VideoCodec::HEVC;
	}
	if (str == "h264" || str == "avc" || str == "h.264" || str == "amd" || str == "nvenc" || str == "qsv" || str == "x264") {
		return VideoCodec::H264;
	}
	if (str == "av1" || str == "amd_av1" || str == "nvenc_av1" || str == "qsv_av1") {
		return VideoCodec::AV1;
	}
	return VideoCodec::H264;
}

using logic::RateControlMode;

inline const char *rate_control_to_string(RateControlMode rc)
{
	return (rc == RateControlMode::CBR) ? "cbr" : "cqp";
}

inline RateControlMode rate_control_from_string(const std::string &str)
{
	return (str == "cbr" || str == "CBR") ? RateControlMode::CBR : RateControlMode::CQP;
}

enum class EncoderPreset {
	Quality = 0,  // Jakość
	Balanced = 1, // Zrównoważony
	Speed = 2     // Szybkość
};

inline const char *encoder_preset_to_string(EncoderPreset p)
{
	switch (p) {
	case EncoderPreset::Quality: return "quality";
	case EncoderPreset::Balanced: return "balanced";
	case EncoderPreset::Speed: return "speed";
	default: return "quality";
	}
}

inline EncoderPreset encoder_preset_from_string(const std::string &str)
{
	if (str == "speed" || str == "fast") return EncoderPreset::Speed;
	if (str == "balanced" || str == "medium") return EncoderPreset::Balanced;
	return EncoderPreset::Quality;
}

struct DisplayInfo {
	int id = 0;
	std::string device_id; // Persistent OS device name e.g. \\.\DISPLAY1
	std::string name;
	uint32_t width = 1920;
	uint32_t height = 1080;
	uint32_t refresh_rate = 60;
	bool is_primary = false;
	double dpi_scale = 1.0;
};

struct RecordingSettings {
	std::string source_id = "primary_display";
	int monitor_id = 0;
	uint32_t base_width = 1920;
	uint32_t base_height = 1080;
	uint32_t output_width = 1920;
	uint32_t output_height = 1080;
	uint32_t fps = 60;

	VideoCodec codec = VideoCodec::H264;
	std::string encoder_id = "x264";
	std::string advanced_encoder_id;
	RateControlMode rate_control = RateControlMode::CQP;
	int quality_cqp = 22;
	uint32_t target_bitrate_kbps = 12000;
	int keyframe_interval_sec = 2;
	EncoderPreset preset = EncoderPreset::Quality;

	uint32_t replay_duration_sec = 60;
	uint32_t replay_memory_mb = 1024;
	std::string output_path;
	std::string scale_type = "lanczos";

	bool advanced_mode_enabled = false;
};

struct RecordingProfileChanges {
	bool base_dimensions = false;
	bool output_dimensions = false;
	bool fps = false;
	bool scale = false;
	bool encoder = false;
	bool rate_control = false;
	bool bitrate = false;
};

class RecordingProfileService {
public:
	static uint32_t calculate_cbr_bitrate_kbps(uint32_t width, uint32_t height, uint32_t fps, VideoCodec codec);
	static uint32_t calculate_recommended_replay_memory_mb(uint32_t duration_sec, uint32_t bitrate_kbps, RateControlMode rc,
	                                                       uint32_t width = 1920, uint32_t height = 1080, uint32_t fps = 60,
	                                                       VideoCodec codec = VideoCodec::AV1);
	static std::pair<uint32_t, uint32_t> downscale_preserving_aspect(uint32_t base_w, uint32_t base_h, uint32_t target_h);
	static std::vector<std::pair<uint32_t, uint32_t>> get_standard_resolutions(uint32_t base_width, uint32_t base_height);
	static std::vector<DisplayInfo> detect_displays();
	static int get_primary_display_index();
	static DisplayInfo get_primary_display();
	static bool is_ultrawide(uint32_t width, uint32_t height);
	static RecordingSettings get_recommended_settings();
	static bool save_settings(config_data *profile, const RecordingSettings &settings,
				  const RecordingProfileChanges &changes);
	static uint32_t make_even(uint32_t v) { return v & ~1u; }
};

} // namespace playtape::core
