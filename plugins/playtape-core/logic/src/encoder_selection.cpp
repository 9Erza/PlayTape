#include "playtape/logic/encoder_selection.hpp"

#include <algorithm>
#include <cctype>

namespace playtape::logic {

namespace {

std::string lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

bool contains(const std::string &haystack, const char *needle)
{
	return haystack.find(needle) != std::string::npos;
}

} // namespace

std::string resolve_recording_encoder_id(const RecordingEncoderConfig &cfg)
{
	if (lower(cfg.output_mode) == "advanced") {
		if (!cfg.adv_rec_encoder.empty() && lower(cfg.adv_rec_encoder) != "none") {
			return cfg.adv_rec_encoder;
		}
		return cfg.adv_stream_encoder; // "none" = use the streaming encoder
	}

	// Simple mode (OBS default when Mode is missing).
	const std::string quality = lower(cfg.simple_rec_quality);
	if (quality == "lossless") {
		return {};
	}
	if (quality == "stream") {
		return cfg.simple_stream_encoder;
	}
	return cfg.simple_rec_encoder;
}

std::string codec_of_encoder_id(const std::string &encoder_id)
{
	const std::string id = lower(encoder_id);
	if (id.empty()) {
		return {};
	}
	if (contains(id, "av1")) {
		return "av1";
	}
	if (contains(id, "hevc") || contains(id, "h265") || contains(id, "265")) {
		return "hevc";
	}
	if (contains(id, "264") || id == "amd" || id == "nvenc" || id == "qsv" || id == "jim_nvenc" ||
	    id == "obs_qsv11" || id == "ffmpeg_nvenc" || contains(id, "x264")) {
		return "h264";
	}
	return {};
}

} // namespace playtape::logic
