#include "game_catalog.hpp"
#include "path_utils.hpp"
#include "logger.hpp"

#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cctype>
#include <cwctype>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace fs = std::filesystem;

namespace playtape {

namespace {

// Helper: Trim whitespace and quotes
std::string trim_tokens(std::string_view str)
{
	size_t start = 0;
	while (start < str.size() && (std::isspace(static_cast<unsigned char>(str[start])) || str[start] == '"')) {
		start++;
	}
	size_t end = str.size();
	while (end > start && (std::isspace(static_cast<unsigned char>(str[end - 1])) || str[end - 1] == '"')) {
		end--;
	}
	return std::string(str.substr(start, end - start));
}

// Minimal, resilient parser for Valve KeyValues (VDF / ACF)
// Extracts key-value string pairs from simple or nested VDF structures
std::vector<std::pair<std::string, std::string>> parse_vdf_key_values(const std::string &content)
{
	std::vector<std::pair<std::string, std::string>> result;
	std::istringstream stream(content);
	std::string line;

	while (std::getline(stream, line)) {
		// Strip comments
		size_t comment_pos = line.find("//");
		if (comment_pos != std::string::npos) {
			line = line.substr(0, comment_pos);
		}

		// Find first quoted string
		size_t q1 = line.find('"');
		if (q1 == std::string::npos) {
			continue;
		}
		size_t q2 = line.find('"', q1 + 1);
		if (q2 == std::string::npos) {
			continue;
		}
		std::string key = line.substr(q1 + 1, q2 - q1 - 1);

		// Find second quoted string
		size_t q3 = line.find('"', q2 + 1);
		if (q3 == std::string::npos) {
			// This might be a section header like "AppState" or "libraryfolders"
			continue;
		}
		size_t q4 = line.find('"', q3 + 1);
		if (q4 == std::string::npos) {
			continue;
		}
		std::string val = line.substr(q3 + 1, q4 - q3 - 1);

		result.emplace_back(std::move(key), std::move(val));
	}

	return result;
}

// Lightweight JSON string field extractor (avoids heavy dependencies for simple manifest reading)
std::string extract_json_string_field(const std::string &json, const std::string &key)
{
	std::string search = "\"" + key + "\"";
	size_t key_pos = json.find(search);
	if (key_pos == std::string::npos) {
		return "";
	}

	size_t colon_pos = json.find(':', key_pos + search.size());
	if (colon_pos == std::string::npos) {
		return "";
	}

	size_t quote_start = json.find('"', colon_pos + 1);
	if (quote_start == std::string::npos) {
		return "";
	}

	size_t quote_end = quote_start + 1;
	while (quote_end < json.size()) {
		if (json[quote_end] == '"' && json[quote_end - 1] != '\\') {
			break;
		}
		quote_end++;
	}

	if (quote_end >= json.size()) {
		return "";
	}

	std::string value = json.substr(quote_start + 1, quote_end - quote_start - 1);

	// Unescape forward slashes and escaped backslashes
	std::string unescaped;
	unescaped.reserve(value.size());
	for (size_t i = 0; i < value.size(); ++i) {
		if (value[i] == '\\' && i + 1 < value.size()) {
			if (value[i + 1] == '\\' || value[i + 1] == '/' || value[i + 1] == '"') {
				unescaped.push_back(value[i + 1]);
				i++;
				continue;
			}
		}
		unescaped.push_back(value[i]);
	}

	return unescaped;
}

std::wstring query_registry_string(HKEY root, const wchar_t *sub_key, const wchar_t *value_name)
{
	HKEY key = nullptr;
	LSTATUS status = RegOpenKeyExW(root, sub_key, 0, KEY_READ | KEY_WOW64_32KEY, &key);
	if (status != ERROR_SUCCESS) {
		status = RegOpenKeyExW(root, sub_key, 0, KEY_READ | KEY_WOW64_64KEY, &key);
	}
	if (status != ERROR_SUCCESS) {
		return L"";
	}

	wchar_t buffer[MAX_PATH] = {0};
	DWORD buffer_size = sizeof(buffer);
	DWORD type = 0;

	status = RegQueryValueExW(key, value_name, nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &buffer_size);
	RegCloseKey(key);

	if (status == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
		return std::wstring(buffer);
	}
	return L"";
}

} // namespace

std::wstring GameCatalog::normalize_path(const std::wstring &path)
{
	std::wstring result = path;
	for (auto &ch : result) {
		if (ch == L'\\') {
			ch = L'/';
		} else {
			ch = static_cast<wchar_t>(towlower(ch));
		}
	}
	// Strip trailing slash
	while (result.size() > 1 && result.back() == L'/') {
		result.pop_back();
	}
	return result;
}

std::string GameCatalog::to_lower_utf8(std::string_view str)
{
	std::string result(str);
	std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return result;
}

GameCatalog::GameCatalog()
{
	load_built_in_exclusions();
	load_built_in_known_games();
}

void GameCatalog::initialize()
{
	refresh_all();
}

void GameCatalog::refresh_all()
{
	std::lock_guard<std::mutex> lock(mutex_);
	refresh_steam_games();
	refresh_epic_games();
	Logger::info("GameCatalog initialized: Steam=" + std::to_string(steam_games_.size()) +
	             ", Epic=" + std::to_string(epic_games_.size()) +
	             ", Manual=" + std::to_string(manual_games_.size()) +
	             ", Known=" + std::to_string(known_games_.size()) +
	             ", Exclusions=" + std::to_string(built_in_exclusions_.size() + custom_exclusions_.size()));
}

void GameCatalog::load_built_in_exclusions()
{
	// System / Windows Shell
	const char *exclusions[] = {
		"playtape.exe",
		"obs64.exe",
		"obs32.exe",
		"obs.exe",
		"explorer.exe",
		"taskmgr.exe",
		"cmd.exe",
		"powershell.exe",
		"pwsh.exe",
		"windowsterminal.exe",
		"conhost.exe",
		"searchhost.exe",
		"startmenuexperiencehost.exe",
		"shellexperiencehost.exe",
		"textinputhost.exe",
		"lockapp.exe",
		"applicationframehost.exe",
		"systemsettings.exe",
		"rundll32.exe",
		"dllhost.exe",
		"svchost.exe",
		"dwm.exe",
		"ctfmon.exe",
		"smartscreen.exe",
		"securityhealthsystray.exe",
		"fontdrvhost.exe",
		"sihost.exe",
		"audiodg.exe",
		// Web Browsers
		"chrome.exe",
		"msedge.exe",
		"firefox.exe",
		"brave.exe",
		"opera.exe",
		"vivaldi.exe",
		// Communication & Everyday Desktop
		"discord.exe",
		"slack.exe",
		"spotify.exe",
		"teams.exe",
		"whatsapp.exe",
		"telegram.exe",
		"notion.exe",
		"zoom.exe",
		// Development & Build Tools
		"devenv.exe",
		"code.exe",
		"git.exe",
		"cmake.exe",
		"ninja.exe",
		"cl.exe",
		// Game Launchers & Platforms (we detect games, not launcher shells)
		"steam.exe",
		"steamservice.exe",
		"steamwebhelper.exe",
		"epicgameslauncher.exe",
		"battlenet.exe",
		"riotclientservices.exe",
		"galaxyclient.exe",
		"gog galaxy.exe",
		"ea desktop.exe",
		"eaconnect_microsoft.exe",
		"ubisoftconnect.exe",
		"upc.exe",
		nullptr
	};

	for (size_t i = 0; exclusions[i] != nullptr; ++i) {
		built_in_exclusions_.insert(to_lower_utf8(exclusions[i]));
	}
}

void GameCatalog::load_built_in_known_games()
{
	// Known standalone / free-to-play games frequently installed outside Steam/Epic
	known_games_ = {
		{"League of Legends", "leagueclientux.exe", L"", GameSource::KnownList, "lol"},
		{"League of Legends", "league of legends.exe", L"", GameSource::KnownList, "lol"},
		{"Valorant", "valorant.exe", L"", GameSource::KnownList, "valorant"},
		{"Valorant", "valorant-win64-shipping.exe", L"", GameSource::KnownList, "valorant"},
		{"Overwatch 2", "overwatch.exe", L"", GameSource::KnownList, "ow2"},
		{"Genshin Impact", "genshinimpact.exe", L"", GameSource::KnownList, "genshin"},
		{"Honkai: Star Rail", "starrail.exe", L"", GameSource::KnownList, "hsr"},
		{"World of Warcraft", "wow.exe", L"", GameSource::KnownList, "wow"},
		{"World of Warcraft", "wowclassic.exe", L"", GameSource::KnownList, "wowclassic"},
		{"Minecraft", "javaw.exe", L"", GameSource::KnownList, "minecraft"},
		{"Minecraft Bedrock", "minecraft.windows.exe", L"", GameSource::KnownList, "minecraft_bedrock"},
		{"Cyberpunk 2077", "cyberpunk2077.exe", L"", GameSource::KnownList, "cyberpunk2077"},
		{"The Witcher 3", "witcher3.exe", L"", GameSource::KnownList, "witcher3"}
	};
}

bool GameCatalog::is_excluded(const std::wstring &exe_path, const std::string &exe_name) const
{
	std::string lower_name = to_lower_utf8(exe_name);
	if (built_in_exclusions_.find(lower_name) != built_in_exclusions_.end()) {
		return true;
	}
	if (custom_exclusions_.find(lower_name) != custom_exclusions_.end()) {
		return true;
	}

	// Also check if normalized full path is in custom exclusions
	if (!exe_path.empty()) {
		std::wstring norm = normalize_path(exe_path);
		int req_len = WideCharToMultiByte(CP_UTF8, 0, norm.c_str(), -1, nullptr, 0, nullptr, nullptr);
		if (req_len > 1) {
			std::string norm_str;
			norm_str.resize(req_len - 1);
			WideCharToMultiByte(CP_UTF8, 0, norm.c_str(), -1, norm_str.data(), req_len, nullptr, nullptr);
			if (custom_exclusions_.find(norm_str) != custom_exclusions_.end()) {
				return true;
			}
		}
	}

	return false;
}

void GameCatalog::add_custom_exclusion(const std::string &exe_name_or_path)
{
	std::lock_guard<std::mutex> lock(mutex_);
	custom_exclusions_.insert(to_lower_utf8(exe_name_or_path));
}

void GameCatalog::clear_custom_exclusions()
{
	std::lock_guard<std::mutex> lock(mutex_);
	custom_exclusions_.clear();
}

bool GameCatalog::refresh_steam_games()
{
	steam_games_.clear();

	std::wstring steam_path = query_registry_string(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
	if (steam_path.empty()) {
		steam_path = query_registry_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath");
	}
	if (steam_path.empty()) {
		steam_path = query_registry_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
	}
	if (steam_path.empty()) {
		// Fallback check common standard location
		if (fs::exists(L"C:\\Program Files (x86)\\Steam")) {
			steam_path = L"C:\\Program Files (x86)\\Steam";
		}
	}

	if (steam_path.empty()) {
		Logger::info("Steam installation not detected on this system.");
		return false;
	}

	fs::path steam_dir(steam_path);
	fs::path vdf_path = steam_dir / "steamapps" / "libraryfolders.vdf";

	std::vector<fs::path> library_paths;
	library_paths.push_back(steam_dir);

	if (fs::exists(vdf_path)) {
		std::ifstream file(to_path(vdf_path));
		if (file.is_open()) {
			std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			auto kvs = parse_vdf_key_values(content);
			for (const auto &[key, val] : kvs) {
				if (key == "path" && !val.empty()) {
					fs::path lib_path(val);
					if (fs::exists(lib_path)) {
						bool already = false;
						for (const auto &p : library_paths) {
							if (fs::equivalent(p, lib_path)) {
								already = true;
								break;
							}
						}
						if (!already) {
							library_paths.push_back(lib_path);
						}
					}
				}
			}
		}
	}

	// Scan appmanifest_*.acf in each library folder
	for (const auto &lib : library_paths) {
		fs::path apps_dir = lib / "steamapps";
		if (!fs::exists(apps_dir)) {
			continue;
		}

		std::error_code ec;
		for (const auto &entry : fs::directory_iterator(apps_dir, ec)) {
			if (!entry.is_regular_file()) {
				continue;
			}
			std::string filename = to_utf8(entry.path().filename());
			if (filename.rfind("appmanifest_", 0) != 0 || entry.path().extension() != ".acf") {
				continue;
			}

			std::ifstream file(entry.path());
			if (!file.is_open()) {
				continue;
			}
			std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			auto kvs = parse_vdf_key_values(content);

			std::string app_id;
			std::string name;
			std::string install_dir;

			for (const auto &[k, v] : kvs) {
				if (k == "appid") {
					app_id = v;
				} else if (k == "name") {
					name = v;
				} else if (k == "installdir") {
					install_dir = v;
				}
			}

			// Filter out Steamworks Common Redistributables or empty manifests
			if (!app_id.empty() && !name.empty() && !install_dir.empty() && app_id != "228980") {
				fs::path full_install_path = apps_dir / "common" / install_dir;
				CatalogGameEntry game;
				game.name = name;
				game.install_dir = normalize_path(full_install_path.wstring());
				game.source = GameSource::Steam;
				game.extra_id = app_id;
				steam_games_.push_back(std::move(game));
			}
		}
	}

	Logger::info("Discovered " + std::to_string(steam_games_.size()) + " Steam games in library.");
	return true;
}

bool GameCatalog::refresh_epic_games()
{
	epic_games_.clear();

	wchar_t program_data[MAX_PATH] = {0};
	DWORD len = GetEnvironmentVariableW(L"ProgramData", program_data, MAX_PATH);
	if (len == 0 || len >= MAX_PATH) {
		return false;
	}

	fs::path epic_manifests = to_path(program_data) / "Epic" / "EpicGamesLauncher" / "Data" / "Manifests";
	if (!fs::exists(epic_manifests)) {
		Logger::debug("Epic Games launcher manifests directory not found (gracefully skipped).");
		return true;
	}

	std::error_code ec;
	for (const auto &entry : fs::directory_iterator(epic_manifests, ec)) {
		if (!entry.is_regular_file() || entry.path().extension() != ".item") {
			continue;
		}

		std::ifstream file(entry.path());
		if (!file.is_open()) {
			continue;
		}

		std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		std::string display_name = extract_json_string_field(content, "DisplayName");
		std::string install_loc = extract_json_string_field(content, "InstallLocation");
		std::string app_name = extract_json_string_field(content, "AppName");
		std::string launch_exe = extract_json_string_field(content, "LaunchExecutable");

		if (!display_name.empty() && !install_loc.empty()) {
			CatalogGameEntry game;
			game.name = display_name;
			fs::path loc_path(install_loc);
			game.install_dir = normalize_path(loc_path.wstring());
			game.exe_name = to_lower_utf8(launch_exe);
			game.source = GameSource::EpicGames;
			game.extra_id = app_name;
			epic_games_.push_back(std::move(game));
		}
	}

	Logger::info("Discovered " + std::to_string(epic_games_.size()) + " Epic Games titles.");
	return true;
}

void GameCatalog::add_manual_game(const std::string &name, const std::wstring &path_or_dir, const std::string &exe_name)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CatalogGameEntry entry;
	entry.name = name;
	entry.install_dir = normalize_path(path_or_dir);
	entry.exe_name = to_lower_utf8(exe_name);
	entry.source = GameSource::ManualCustom;
	manual_games_.push_back(std::move(entry));
}

void GameCatalog::clear_manual_games()
{
	std::lock_guard<std::mutex> lock(mutex_);
	manual_games_.clear();
}

bool GameCatalog::match_game(const std::wstring &exe_path,
                            const std::string &exe_name,
                            const std::string &window_title,
                            GameIdentity &out_identity) const
{
	std::string lower_exe = to_lower_utf8(exe_name);
	std::wstring norm_path = normalize_path(exe_path);

	// Exclusions take precedence
	if (is_excluded(exe_path, exe_name)) {
		return false;
	}

	std::lock_guard<std::mutex> lock(mutex_);

	// 1. Check manual custom games
	for (const auto &g : manual_games_) {
		if (!g.exe_name.empty() && g.exe_name == lower_exe) {
			out_identity.game_name = g.name;
			out_identity.source = GameSource::ManualCustom;
			out_identity.extra_id = g.extra_id;
			return true;
		}
		if (!g.install_dir.empty() && norm_path.rfind(g.install_dir, 0) == 0) {
			out_identity.game_name = g.name;
			out_identity.source = GameSource::ManualCustom;
			out_identity.extra_id = g.extra_id;
			return true;
		}
	}

	// 2. Check Steam games by install directory prefix
	for (const auto &g : steam_games_) {
		if (!g.install_dir.empty()) {
			// Prefix match: exe_path starts with install_dir
			if (norm_path.rfind(g.install_dir + L"/", 0) == 0 || norm_path == g.install_dir) {
				out_identity.game_name = g.name;
				out_identity.source = GameSource::Steam;
				out_identity.extra_id = g.extra_id;
				return true;
			}
		}
	}

	// 3. Check Epic Games by install directory or launch executable
	for (const auto &g : epic_games_) {
		if (!g.install_dir.empty()) {
			if (norm_path.rfind(g.install_dir + L"/", 0) == 0 || norm_path == g.install_dir) {
				out_identity.game_name = g.name;
				out_identity.source = GameSource::EpicGames;
				out_identity.extra_id = g.extra_id;
				return true;
			}
		}
		if (!g.exe_name.empty() && g.exe_name == lower_exe) {
			out_identity.game_name = g.name;
			out_identity.source = GameSource::EpicGames;
			out_identity.extra_id = g.extra_id;
			return true;
		}
	}

	// 4. Check known games list
	for (const auto &g : known_games_) {
		if (g.exe_name == lower_exe) {
			out_identity.game_name = g.name;
			out_identity.source = GameSource::KnownList;
			out_identity.extra_id = g.extra_id;
			return true;
		}
	}

	return false;
}

size_t GameCatalog::steam_game_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return steam_games_.size();
}

size_t GameCatalog::epic_game_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return epic_games_.size();
}

size_t GameCatalog::manual_game_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return manual_games_.size();
}

size_t GameCatalog::total_game_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return steam_games_.size() + epic_games_.size() + manual_games_.size() + known_games_.size();
}

} // namespace playtape
