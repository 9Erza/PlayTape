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

std::string texture_encoder_of(const std::string &active_id)
{
	static const std::pair<const char *, const char *> kRerouted[] = {
		{"obs_nvenc_h264_soft", "obs_nvenc_h264_tex"}, {"obs_nvenc_hevc_soft", "obs_nvenc_hevc_tex"},
		{"obs_nvenc_av1_soft", "obs_nvenc_av1_tex"},   {"h264_fallback_amf", "h264_texture_amf"},
		{"h265_fallback_amf", "h265_texture_amf"},     {"av1_fallback_amf", "av1_texture_amf"},
		{"obs_qsv11_soft_v2", "obs_qsv11_v2"},         {"obs_qsv11_hevc_soft", "obs_qsv11_hevc"},
		{"obs_qsv11_av1_soft", "obs_qsv11_av1"},
	};
	for (const auto &[variant, texture] : kRerouted) {
		if (active_id == variant) {
			return texture;
		}
	}
	return active_id;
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
	    id == "obs_qsv11" || id == "obs_qsv11_v2" || id == "ffmpeg_nvenc" || contains(id, "x264")) {
		return "h264";
	}
	return {};
}

std::string short_gpu_name(const std::string &full_name)
{
	std::string name = full_name;
	auto erase_all = [&name](const std::string &what) {
		for (size_t pos = name.find(what); pos != std::string::npos; pos = name.find(what)) {
			name.erase(pos, what.size());
		}
	};
	erase_all("(R)");
	erase_all("(TM)");
	erase_all("(tm)");
	for (const char *prefix : {"AMD ", "NVIDIA "}) {
		const std::string p(prefix);
		if (name.rfind(p, 0) == 0) {
			name.erase(0, p.size());
		}
	}
	// collapse whitespace and trim
	std::string out;
	bool space = false;
	for (char c : name) {
		if (c == ' ' || c == '	') {
			space = !out.empty();
			continue;
		}
		if (space) {
			out += ' ';
			space = false;
		}
		out += c;
	}
	return out;
}

} // namespace playtape::logic
