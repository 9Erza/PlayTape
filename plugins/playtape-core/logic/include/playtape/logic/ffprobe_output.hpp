#pragma once

// T-09: fields from `ffprobe -print_format json -show_format -show_streams`.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace playtape::logic {

struct ProbeVideo {
	int width = 0;
	int height = 0;
	std::string codec;
	std::optional<int> fps; // from r_frame_rate; 0 = unreadable, empty = not reported
};

struct ProbeInfo {
	std::optional<double> duration_seconds; // empty when missing or not a number ("N/A")
	std::optional<uint64_t> size_bytes;
	std::optional<ProbeVideo> video; // the last video stream
	int audio_tracks = 0;
};

// false when json is not a JSON object (also truncated output).
bool parse_ffprobe_output(std::string_view json, ProbeInfo &out);

} // namespace playtape::logic
