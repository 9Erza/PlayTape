#pragma once

// L-02: file names like "Counter-Strike 2 2026-11-28 01-23-45" instead of OBS's "Replay ...".

#include <cstdio>
#include <string>

namespace playtape::logic {

// Removes characters Windows does not allow in file names (<>:"/\|?* and control chars),
// collapses whitespace and trims trailing dots/spaces. Empty result -> "Clip".
inline std::string sanitize_file_component(const std::string &in)
{
	std::string out;
	bool space = false;
	for (unsigned char c : in) {
		if (c < 32 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' ||
		    c == '?' || c == '*') {
			space = !out.empty();
			continue;
		}
		if (c == ' ' || c == '\t') {
			space = !out.empty();
			continue;
		}
		if (space) {
			out += ' ';
			space = false;
		}
		out += static_cast<char>(c);
	}
	while (!out.empty() && (out.back() == '.' || out.back() == ' ')) {
		out.pop_back();
	}
	if (out.size() > 80) {
		out.resize(80); // keep full paths well below MAX_PATH
		while (!out.empty() && (out.back() == '.' || out.back() == ' ')) {
			out.pop_back();
		}
	}
	return out.empty() ? std::string("Clip") : out;
}

// "<game> YYYY-MM-DD HH-mm-ss" (no extension).
inline std::string clip_base_name(const std::string &game, int year, int month, int day, int hour, int minute,
				  int second)
{
	char stamp[32];
	std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d %02d-%02d-%02d", year, month, day, hour, minute, second);
	return sanitize_file_component(game) + " " + stamp;
}

} // namespace playtape::logic
