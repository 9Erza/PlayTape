#pragma once

// DEV-08: where PlayTape's own files (diagnostics, crash reports) go.

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace playtape::logic {

// Same rule as OBS (frontend/obs-main.cpp): --portable, -p or a marker file in the install root.
inline bool is_portable_launch(const std::vector<std::wstring> &args, const std::filesystem::path &root)
{
	const auto is_flag = [](const std::wstring &arg) { return arg == L"--portable" || arg == L"-p"; };
	const auto is_marker = [&root](const char *name) {
		std::error_code ec;
		return std::filesystem::exists(root / name, ec);
	};
	const char *markers[] = {"portable_mode", "obs_portable_mode", "portable_mode.txt", "obs_portable_mode.txt"};
	return std::any_of(args.begin(), args.end(), is_flag) ||
	       std::any_of(std::begin(markers), std::end(markers), is_marker);
}

// A portable launch never leaves the install root; so does one without a known %APPDATA%.
inline std::filesystem::path data_dir(const std::vector<std::wstring> &args, const std::filesystem::path &root,
				      const std::filesystem::path &appdata)
{
	if (appdata.empty() || is_portable_launch(args, root)) {
		return root / "config" / "PlayTape";
	}
	return appdata / "PlayTape";
}

} // namespace playtape::logic
