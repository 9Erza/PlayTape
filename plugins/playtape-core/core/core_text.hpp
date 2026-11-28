#pragma once

// I-01j: localized text for messages produced in core/ (status lines, errors, Smart Clip event names).
// Same lookup as frontend tr_text(), but returns UTF-8 std::string so core stays Qt-free in its API.
// Without a loaded locale (headless tests) the Polish fallback is returned.

#include <obs-module.h>

#include <string>

namespace playtape::core {

inline std::string core_text(const char *key, const char *fallback)
{
	const char *text = obs_module_text(key);
	if (text && *text && std::string(text) != key) {
		return text;
	}
	return fallback ? fallback : key;
}

// core_text() with "%1" replaced by `arg`.
inline std::string core_text_arg(const char *key, const char *fallback, const std::string &arg)
{
	std::string s = core_text(key, fallback);
	const auto pos = s.find("%1");
	if (pos != std::string::npos) {
		s.replace(pos, 2, arg);
	}
	return s;
}

} // namespace playtape::core
