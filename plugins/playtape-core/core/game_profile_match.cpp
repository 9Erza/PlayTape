#include "game_profile_match.hpp"

#include "core_text.hpp"
#include "path_utils.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace playtape::core {

namespace {

namespace fs = std::filesystem;

std::string lower(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(),
		       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
	return text;
}

std::string folder_key(const std::string &folder)
{
	std::string key = lower(folder);
	std::replace(key.begin(), key.end(), '\\', '/');
	return key;
}

bool same_folder(const GameProfile &profile, const std::string &exe, const std::string &folder)
{
	return lower(profile.exe_name) == exe && !profile.install_dir.empty() && folder_key(profile.install_dir) == folder;
}

bool install_folder_gone(const GameProfile &profile)
{
	std::error_code ec;
	return !profile.install_dir.empty() && !fs::exists(to_path(profile.install_dir), ec);
}

bool runs_from_existing_file(const GameIdentity &identity)
{
	std::error_code ec;
	return !identity.exe_path.empty() && fs::exists(to_path(identity.exe_path), ec);
}

struct CaptureDefaults {
	CaptureMethod method = CaptureMethod::GameCapture;
	AspectRatioMode aspect = AspectRatioMode::Fit;
};

// M5-F: Counter-Strike 2 is played 4:3 stretched; the League client is a normal window.
CaptureDefaults capture_defaults(const GameIdentity &identity)
{
	const std::string exe = lower(identity.exe_name);
	if (exe == "cs2.exe" || identity.extra_id == "730") {
		return {CaptureMethod::GameCapture, AspectRatioMode::Stretch};
	}
	if (exe == "leagueclientux.exe") {
		return {CaptureMethod::WindowCapture, AspectRatioMode::Fit};
	}
	return {};
}

} // namespace

std::string install_dir_of(const GameIdentity &identity)
{
	if (identity.exe_path.empty()) {
		return {};
	}
	try {
		return to_utf8(to_path(identity.exe_path).parent_path());
	} catch (const std::exception &) {
		return {}; // a path Windows cannot express as UTF-8
	}
}

std::optional<std::string> profile_in_same_folder(const ProfileMap &profiles, const GameIdentity &identity)
{
	if (identity.exe_name.empty() || identity.exe_path.empty()) {
		return std::nullopt;
	}
	const std::string exe = lower(identity.exe_name);
	const std::string folder = folder_key(install_dir_of(identity));
	for (const auto &[id, profile] : profiles) {
		if (same_folder(profile, exe, folder)) {
			return id;
		}
	}
	return std::nullopt;
}

std::optional<std::string> only_profile_with_exe(const ProfileMap &profiles, const GameIdentity &identity)
{
	if (identity.exe_name.empty()) {
		return std::nullopt;
	}
	const std::string exe = lower(identity.exe_name);
	std::optional<std::string> match;
	for (const auto &[id, profile] : profiles) {
		if (lower(profile.exe_name) != exe) {
			continue;
		}
		if (match) {
			return std::nullopt;
		}
		match = id;
	}
	return match;
}

ExeMatch classify_exe_match(const GameProfile &existing, const GameIdentity &identity)
{
	if (install_folder_gone(existing) && runs_from_existing_file(identity)) {
		return ExeMatch::Moved;
	}
	if (existing.install_dir.empty() || identity.exe_path.empty()) {
		return ExeMatch::Same;
	}
	return ExeMatch::OtherGame;
}

GameProfile new_game_profile(const GameIdentity &identity, const std::string &profile_id, int64_t now)
{
	GameProfile profile;
	profile.profile_id = profile_id;
	profile.game_name = identity.game_name.empty() ? identity.exe_name : identity.game_name;
	profile.exe_name = identity.exe_name;
	profile.install_dir = install_dir_of(identity);
	profile.scene_name = "PlayTape - " + profile.game_name;

	const CaptureDefaults defaults = capture_defaults(identity);
	profile.capture_method = defaults.method;
	profile.active_capture_method = defaults.method;
	profile.aspect_ratio_mode = defaults.aspect;

	profile.created_at = now;
	profile.updated_at = now;
	return profile;
}

GameProfile default_game_profile(int64_t now)
{
	GameProfile profile;
	profile.profile_id = "default";
	profile.game_name = core_text("PlayTape.Profiles.GenericGame", "Gra ogólna");
	profile.scene_name = "PlayTape - Scena domyślna"; // PT_NO_LOC: OBS scene identifier
	profile.created_at = now;
	profile.updated_at = now;
	return profile;
}

} // namespace playtape::core
