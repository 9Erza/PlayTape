#pragma once

// ST-01: quick source tiles and source renaming rules shared with the Studio UI.
// Pure C++ so the regression cases (text_gdiplus_v2 tile, unchanged name) are tested
// without an OBS scene.

#include <string>

namespace playtape::logic {

// Quick-add tiles may receive any registered text source id. OBS ships
// text_gdiplus, text_gdiplus_v2 and (in newer builds) text_gdiplus_v3.
inline bool is_text_source_id(const std::string &id)
{
	return id == "text_gdiplus" || id == "text_gdiplus_v2" || id == "text_gdiplus_v3";
}

inline std::string trim_source_name(const std::string &name)
{
	const auto begin = name.find_first_not_of(" \t\r\n");
	if (begin == std::string::npos) {
		return {};
	}
	const auto end = name.find_last_not_of(" \t\r\n");
	return name.substr(begin, end - begin + 1);
}

// Confirming the current name (or only adding spaces) must not touch the scene.
inline bool source_rename_is_change(const std::string &current_name, const std::string &proposed_name)
{
	const std::string trimmed = trim_source_name(proposed_name);
	return !trimmed.empty() && trimmed != current_name;
}

} // namespace playtape::logic
