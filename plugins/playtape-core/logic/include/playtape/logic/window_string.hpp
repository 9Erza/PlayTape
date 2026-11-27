#pragma once

// C-02: OBS "window" setting string for game/window/audio-process capture.
// Format: "title:class:exe", where each field is encoded the same way as
// libobs/util/windows/window-helpers.c (encode_dstr): '#' -> "#22" first, then ':' -> "#3A".
// Pure C++ (no OBS/Qt) so it can be unit tested.

#include <string>

namespace playtape::logic {

inline void replace_all_in_place(std::string &s, const std::string &from, const std::string &to)
{
	if (from.empty()) {
		return;
	}
	std::string::size_type pos = 0;
	while ((pos = s.find(from, pos)) != std::string::npos) {
		s.replace(pos, from.size(), to);
		pos += to.size();
	}
}

inline std::string encode_obs_window_field(std::string field)
{
	replace_all_in_place(field, "#", "#22");
	replace_all_in_place(field, ":", "#3A");
	return field;
}

inline std::string format_obs_window_string(const std::string &title, const std::string &win_class,
					    const std::string &exe)
{
	return encode_obs_window_field(title) + ":" + encode_obs_window_field(win_class) + ":" +
	       encode_obs_window_field(exe);
}

} // namespace playtape::logic
