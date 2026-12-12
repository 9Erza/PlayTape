#pragma once

#include <string>
#include <vector>
#include <optional>
#include <cstdint>

namespace playtape {

enum class GpuVendor {
	Unknown,
	AMD,
	NVIDIA,
	Intel,
	Apple
};

struct HardwareEncoder {
	std::string simple_name;    // e.g. "amd_av1", "amd_hevc", "amd", "nvenc_av1", "nvenc_hevc", "nvenc", "qsv_av1", "qsv_hevc", "qsv", "x264"
	std::string obs_encoder_id; // e.g. "av1_texture_amf", "h265_texture_amf", "h264_texture_amf", etc.
	std::string display_name;
	GpuVendor vendor = GpuVendor::Unknown;
	bool is_av1 = false;
	bool is_hevc = false;
	bool is_hardware = false;
	bool is_functional = false;
};

class EncoderManager {
public:
	static EncoderManager &instance();

	EncoderManager();
	~EncoderManager() = default;

	void detect_encoders();
	// E-04: every query detects lazily, so callers never see an empty (undetected) list.
	void ensure_detected() const;
	const std::vector<HardwareEncoder> &available_encoders() const
	{
		ensure_detected();
		return encoders_;
	}
	std::optional<HardwareEncoder> best_recommended_encoder() const;
	std::optional<HardwareEncoder> highest_quality_hardware_encoder() const;
	std::optional<HardwareEncoder> find_best_for_codec(const std::string &codec) const;
	// Looks up by simple name ("amd") or OBS encoder id ("h264_texture_amf").
	std::optional<HardwareEncoder> find_by_any_id(const std::string &id) const;
	// E-04: the encoder OBS actually uses for recording in the current profile (nullopt in tests
	// or when it cannot be determined). recorded_id receives the raw id from the profile.
	std::optional<HardwareEncoder> current_recording_encoder(std::string *recorded_id = nullptr) const;
	bool hardware_recording_configured() const;

	std::string get_primary_gpu_name() const;

private:
	std::vector<HardwareEncoder> encoders_;
	bool detected_ = false;
};

} // namespace playtape
