#include "playtape/logic/ffprobe_output.hpp"

#include "playtape/logic/json_value.hpp"

#include <charconv>
#include <climits>
#include <cmath>
#include <locale>
#include <sstream>

namespace playtape::logic {

namespace {

template<typename T> std::optional<T> parse_integer(std::string_view text)
{
	T value{};
	const auto res = std::from_chars(text.data(), text.data() + text.size(), value);
	if (res.ec != std::errc() || res.ptr != text.data() + text.size()) {
		return std::nullopt;
	}
	return value;
}

// ffprobe prints numbers as strings with a '.' separator.
std::optional<double> parse_number(const std::string &text)
{
	std::istringstream stream(text);
	stream.imbue(std::locale::classic());
	double value = 0.0;
	if (!(stream >> value) || stream.peek() != std::char_traits<char>::eof() || !std::isfinite(value) ||
	    value < 0.0) {
		return std::nullopt;
	}
	return value;
}

// "60000/1001" -> 60, "30" -> 30, anything unreadable -> 0.
int parse_frame_rate(std::string_view rate)
{
	const size_t slash = rate.find('/');
	if (slash == std::string_view::npos) {
		const auto whole = parse_integer<int>(rate);
		return whole && *whole > 0 ? *whole : 0;
	}
	const auto num = parse_number(std::string(rate.substr(0, slash)));
	const auto den = parse_integer<int>(rate.substr(slash + 1));
	if (!num || !den || *den <= 0) {
		return 0;
	}
	const double fps = std::round(*num / *den);
	return fps <= INT_MAX ? static_cast<int>(fps) : 0;
}

} // namespace

bool parse_ffprobe_output(std::string_view json, ProbeInfo &out)
{
	const auto root = JsonValue::parse(json);
	if (!root || !root->is_object()) {
		return false;
	}

	ProbeInfo info;
	const JsonValue &format = (*root)["format"];
	info.duration_seconds = parse_number(format["duration"].as_string());
	info.size_bytes = parse_integer<uint64_t>(format["size"].as_string());

	for (const JsonValue &stream : (*root)["streams"].elements()) {
		const std::string &type = stream["codec_type"].as_string();
		if (type == "video") {
			ProbeVideo video;
			video.width = stream["width"].as_int(0);
			video.height = stream["height"].as_int(0);
			video.codec = stream["codec_name"].as_string();
			const std::string &rate = stream["r_frame_rate"].as_string();
			if (!rate.empty()) {
				video.fps = parse_frame_rate(rate);
			} else if (info.video) {
				video.fps = info.video->fps;
			}
			info.video = std::move(video);
		} else if (type == "audio") {
			++info.audio_tracks;
		}
	}

	out = std::move(info);
	return true;
}

} // namespace playtape::logic
