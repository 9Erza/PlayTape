#pragma once

// Shared localization helper for PlayTape UI (used by the workspace and extracted views).

#include <QString>

#include <obs-module.h>

#include <string>

namespace playtape::frontend {

inline QString tr_text(const char *key, const char *fallback = nullptr)
{
	const char *text = obs_module_text(key);
	if (text && *text && std::string(text) != key) {
		return QString::fromUtf8(text);
	}
	return fallback ? QString::fromUtf8(fallback) : QString::fromUtf8(key);
}

} // namespace playtape::frontend
