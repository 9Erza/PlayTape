#pragma once

// L-05: PlayTape keeps paths in std::string as UTF-8 (Qt, libobs and the config all use UTF-8).
// std::filesystem::path(std::string) and path::string() use the process ANSI code page on
// Windows instead, which mangles non-ASCII paths such as "C:\Users\Łukasz". Always convert
// through these helpers.

#include <filesystem>
#include <string>

namespace playtape::core {

inline std::filesystem::path to_path(const std::string &utf8)
{
	return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

inline std::filesystem::path to_path(const char *utf8)
{
	return to_path(std::string(utf8 ? utf8 : ""));
}

inline std::filesystem::path to_path(const std::wstring &wide)
{
	return std::filesystem::path(wide);
}

inline std::filesystem::path to_path(const wchar_t *wide)
{
	return std::filesystem::path(wide ? wide : L"");
}

inline const std::filesystem::path &to_path(const std::filesystem::path &p)
{
	return p;
}

inline std::string to_utf8(const std::filesystem::path &p)
{
	const std::u8string u8 = p.u8string();
	return std::string(u8.begin(), u8.end());
}

// The folder itself or its closest parent that exists: clip folders are only created on the
// first save, so disk space has to be measured on what is already there.
inline std::filesystem::path closest_existing(std::filesystem::path folder)
{
	std::error_code ec;
	while (folder.has_relative_path() && !std::filesystem::exists(folder, ec)) {
		folder = folder.parent_path();
	}
	return folder;
}

} // namespace playtape::core
