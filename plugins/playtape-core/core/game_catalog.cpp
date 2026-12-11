#include "game_catalog.hpp"
#include "xbox_game_manifest.hpp"
#include "path_utils.hpp"
#include "logger.hpp"
#include "playtape/logic/vdf_parser.hpp"
#include "playtape/logic/user_games.hpp"
#include "playtape/logic/launcher_metadata.hpp"

#include <windows.h>
#include <QFile>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <set>
#include <cctype>
#include <cwctype>
#include <tuple>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace fs = std::filesystem;

namespace playtape {

using logic::extract_json_string_field;
using logic::parse_vdf_key_values;

namespace {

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

std::wstring find_steam_root()
{
	const std::tuple<HKEY, const wchar_t *, const wchar_t *> locations[] = {
		{HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"},
		{HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath"},
		{HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath"},
	};
	for (const auto &[hive, key, value] : locations) {
		const std::wstring path = query_registry_string(hive, key, value);
		if (!path.empty()) return path;
	}
	// Fallback: the common standard location.
	const std::wstring standard = L"C:\\Program Files (x86)\\Steam";
	return fs::exists(standard) ? standard : std::wstring();
}

std::string read_text(const fs::path &path)
{
	std::ifstream file(path);
	return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

void add_library(std::vector<fs::path> &libraries, const fs::path &library)
{
	if (!fs::exists(library)) return;
	const bool known = std::any_of(libraries.begin(), libraries.end(),
				       [&](const fs::path &other) { return fs::equivalent(other, library); });
	if (!known) libraries.push_back(library);
}

// The Steam folder itself plus every library listed in libraryfolders.vdf.
std::vector<fs::path> steam_library_paths(const fs::path &steam_dir)
{
	std::vector<fs::path> libraries{steam_dir};
	const auto content = read_text(steam_dir / "steamapps" / "libraryfolders.vdf");
	for (const auto &[key, value] : parse_vdf_key_values(content)) {
		if (key == "path" && !value.empty()) add_library(libraries, to_path(value)); // L-12: VDF values are UTF-8
	}
	return libraries;
}

bool is_steam_manifest(const fs::directory_entry &entry)
{
	return entry.is_regular_file() && to_utf8(entry.path().filename()).rfind("appmanifest_", 0) == 0 &&
	       entry.path().extension() == ".acf";
}

// Empty for incomplete manifests and for Steam tools that are not games.
std::optional<CatalogGameEntry> read_steam_manifest(const fs::path &manifest, const fs::path &apps_dir)
{
	std::string app_id;
	std::string name;
	std::string install_dir;
	for (const auto &[key, value] : parse_vdf_key_values(read_text(manifest))) {
		if (key == "appid") app_id = value;
		else if (key == "name") name = value;
		else if (key == "installdir") install_dir = value;
	}

	// Steamworks Common Redistributables, SteamVR, Wallpaper Engine
	static const std::set<std::string> non_game_app_ids = {"228980", "250820", "431960"};
	const bool complete = !app_id.empty() && !name.empty() && !install_dir.empty();
	if (!complete || non_game_app_ids.count(app_id) > 0) return std::nullopt;

	CatalogGameEntry game;
	game.name = name;
	game.install_dir = GameCatalog::normalize_path((apps_dir / "common" / to_path(install_dir)).wstring()); // L-12
	game.source = GameSource::Steam;
	game.extra_id = app_id;
	return game;
}

void scan_steam_library(const fs::path &library, std::vector<CatalogGameEntry> &games)
{
	const fs::path apps_dir = library / "steamapps";
	std::error_code ec;
	for (const auto &entry : fs::directory_iterator(apps_dir, ec)) {
		if (!is_steam_manifest(entry)) continue;
		if (auto game = read_steam_manifest(entry.path(), apps_dir)) games.push_back(std::move(*game));
	}
}

// path and dir are normalized (lower case, forward slashes, no trailing slash).
bool is_inside(const std::wstring &path, const std::wstring &dir)
{
	if (dir.empty() || path.rfind(dir, 0) != 0) return false;
	return path.size() == dir.size() || path[dir.size()] == L'/' || dir.back() == L'/';
}

bool has_exe(const CatalogGameEntry &game, const std::string &lower_exe)
{
	return !game.exe_name.empty() && game.exe_name == lower_exe;
}

template<typename Predicate>
const CatalogGameEntry *find_game(const std::vector<CatalogGameEntry> &games, Predicate matches)
{
	const auto found = std::find_if(games.begin(), games.end(), matches);
	return found == games.end() ? nullptr : &*found;
}

void assign_identity(const CatalogGameEntry &game, GameIdentity &identity)
{
	identity.game_name = game.name;
	identity.source = game.source;
	identity.extra_id = game.extra_id;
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
	refresh_registry_launchers();
	xbox_matches_.clear();
	Logger::info("GameCatalog initialized: Steam=" + std::to_string(steam_games_.size()) +
	             ", Epic=" + std::to_string(epic_games_.size()) +
	             ", Registry launchers=" + std::to_string(launcher_games_.size()) +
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
		// Steam / launcher helpers (D-02)
		"steam.exe",
		"steamwebhelper.exe",
		"steamservice.exe",
		"gameoverlayui.exe",
		"steamerrorreporter.exe",
		"steamerrorreporter64.exe",
		// Tools that are not games
		"wallpaper32.exe",
		"wallpaper64.exe",
		"webwallpaper32.exe",
		"webwallpaper64.exe",
		"vrmonitor.exe",
		"vrserver.exe",
		"vrdashboard.exe",
		"unitycrashhandler32.exe",
		"unitycrashhandler64.exe",
		"crashreportclient.exe",
		"crashpad_handler.exe",
		// LoL client (the match runs as League of Legends.exe)
		"leagueclient.exe",
		"leagueclientux.exe",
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
		"battle.net.exe",
		"battle.net launcher.exe",
		"blizzard uninstaller.exe",
		"riotclientservices.exe",
		"galaxyclient.exe",
		"gog galaxy.exe",
		"ea desktop.exe",
		"eadesktop.exe",
		"ealauncher.exe",
		"eabackgroundservice.exe",
		"eaconnect_microsoft.exe",
		"gamingapp.exe",
		"xboxapp.exe",
		"gamebar.exe",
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
		{"League of Legends", "league of legends.exe", L"", GameSource::KnownList, "lol"},
		{"Valorant", "valorant.exe", L"", GameSource::KnownList, "valorant"},
		{"Valorant", "valorant-win64-shipping.exe", L"", GameSource::KnownList, "valorant"},
		{"Overwatch 2", "overwatch.exe", L"", GameSource::KnownList, "ow2"},
		{"Diablo IV", "diablo iv.exe", L"", GameSource::KnownList, "diablo4"},
		{"Call of Duty", "cod.exe", L"", GameSource::KnownList, "cod"},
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

bool GameCatalog::refresh_steam_games(const std::wstring &steam_root)
{
	steam_games_.clear();

	const std::wstring steam_path = steam_root.empty() ? find_steam_root() : steam_root;
	if (steam_path.empty()) {
		Logger::info("Steam installation not detected on this system.");
		return false;
	}

	for (const auto &library : steam_library_paths(fs::path(steam_path))) {
		scan_steam_library(library, steam_games_);
	}

	Logger::info("Discovered " + std::to_string(steam_games_.size()) + " Steam games in library.");
	return true;
}

namespace {

std::string wide_to_utf8(const std::wstring &w)
{
	if (w.empty()) return {};
	const int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
	std::string out(static_cast<size_t>(len), '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
	return out;
}

std::wstring reg_string(HKEY key, const wchar_t *value)
{
	wchar_t buf[1024] = {0};
	DWORD size = sizeof(buf);
	if (RegGetValueW(key, nullptr, value, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) {
		return {};
	}
	return buf;
}

// The two registry views may share some keys. Callers deduplicate game entries.
template<typename Fn> void for_each_subkey(const wchar_t *path, Fn fn, HKEY hive = HKEY_LOCAL_MACHINE)
{
	for (const REGSAM view : {KEY_WOW64_32KEY, KEY_WOW64_64KEY}) {
		HKEY root = nullptr;
		if (RegOpenKeyExW(hive, path, 0, KEY_READ | view, &root) != ERROR_SUCCESS) {
			continue;
		}
		wchar_t name[256];
		for (DWORD i = 0;; ++i) {
			DWORD name_len = 256;
			if (RegEnumKeyExW(root, i, name, &name_len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
				break;
			}
			HKEY sub = nullptr;
			if (RegOpenKeyExW(root, name, 0, KEY_READ | view, &sub) == ERROR_SUCCESS) {
				fn(sub, std::wstring(name, name_len));
				RegCloseKey(sub);
			}
		}
		RegCloseKey(root);
	}
}

bool is_installed_directory(const std::wstring &location)
{
	const fs::path dir(location);
	std::error_code error;
	return dir.is_absolute() && dir.has_relative_path() && fs::is_directory(dir, error);
}

std::optional<CatalogGameEntry> match_packaged_game(const std::wstring &exe_path, std::string_view family)
{
	const auto identity = logic::package_identity_name(family);
	if (identity.empty()) {
		return std::nullopt;
	}
	const QString package_name = QString::fromUtf8(identity.data(), static_cast<qsizetype>(identity.size()));
	const fs::path executable(exe_path);
	auto directory = executable.parent_path();
	for (int depth = 0; depth < 8 && directory.has_relative_path(); ++depth, directory = directory.parent_path()) {
		QFile config(QString::fromStdWString((directory / L"MicrosoftGame.config").wstring()));
		if (!config.open(QIODevice::ReadOnly) || config.size() > 1024 * 1024) {
			continue;
		}
		const QString relative = QString::fromStdWString(executable.lexically_relative(directory).generic_wstring());
		const auto name = core::match_xbox_game_manifest(config.readAll(), package_name, relative);
		if (name) {
			CatalogGameEntry game;
			game.name = name->toStdString();
			game.source = GameSource::Xbox;
			game.extra_id = std::string(family);
			return game;
		}
	}
	return std::nullopt;
}

} // namespace

bool GameCatalog::refresh_registry_launchers()
{
	launcher_games_.clear();

	// GOG: HKLM\SOFTWARE\(WOW6432Node\)GOG.com\Games\<id> -> gameName, path, exe
	for_each_subkey(L"SOFTWARE\\GOG.com\\Games", [this](HKEY key, const std::wstring &id) {
		const std::wstring name = reg_string(key, L"gameName");
		const std::wstring dir = reg_string(key, L"path");
		if (name.empty() || dir.empty()) return;
		CatalogGameEntry game;
		game.name = wide_to_utf8(name);
		game.install_dir = normalize_path(dir);
		const std::wstring exe = reg_string(key, L"exe");
		if (!exe.empty()) {
			game.exe_name = to_lower_utf8(wide_to_utf8(std::filesystem::path(exe).filename().wstring()));
		}
		game.source = GameSource::Gog;
		game.extra_id = wide_to_utf8(id);
		launcher_games_.push_back(std::move(game));
	});

	// Ubisoft Connect: HKLM\SOFTWARE\(WOW6432Node\)Ubisoft\Launcher\Installs\<id> -> InstallDir
	for_each_subkey(L"SOFTWARE\\Ubisoft\\Launcher\\Installs", [this](HKEY key, const std::wstring &id) {
		const std::wstring dir = reg_string(key, L"InstallDir");
		if (dir.empty()) return;
		const std::string name = logic::name_from_install_dir(wide_to_utf8(dir));
		if (name.empty()) return;
		CatalogGameEntry game;
		game.name = name;
		game.install_dir = normalize_path(dir);
		game.source = GameSource::Ubisoft;
		game.extra_id = wide_to_utf8(id);
		launcher_games_.push_back(std::move(game));
	});

	for_each_subkey(L"SOFTWARE\\EA Games", [this](HKEY key, const std::wstring &id) {
		std::wstring dir = reg_string(key, L"Install Dir");
		if (dir.empty()) dir = reg_string(key, L"InstallDir");
		if (!is_installed_directory(dir)) return;
		const auto label = reg_string(key, L"DisplayName");
		const auto name = label.empty() ? logic::name_from_install_dir(wide_to_utf8(dir)) : wide_to_utf8(label);
		launcher_games_.push_back({name, {}, normalize_path(dir), GameSource::EaApp, wide_to_utf8(id)});
	});

	const wchar_t *uninstall = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
	const auto battle_net_entry = [this](HKEY key, const std::wstring &) {
		const auto id = logic::battle_net_product_id(wide_to_utf8(reg_string(key, L"UninstallString")));
		if (id.empty()) return;
		const auto name = reg_string(key, L"DisplayName");
		const auto dir = reg_string(key, L"InstallLocation");
		if (name.empty() || !is_installed_directory(dir)) return;
		launcher_games_.push_back({wide_to_utf8(name), {}, normalize_path(dir), GameSource::BattleNet, id});
	};
	for_each_subkey(uninstall, battle_net_entry);
	for_each_subkey(uninstall, battle_net_entry, HKEY_CURRENT_USER);

	std::set<std::tuple<GameSource, std::wstring, std::string>> seen;
	std::erase_if(launcher_games_, [&seen](const CatalogGameEntry &game) {
		return !seen.emplace(game.source, game.install_dir, game.exe_name).second;
	});
	const auto count = [this](GameSource source) {
		return std::count_if(launcher_games_.begin(), launcher_games_.end(),
				     [source](const auto &game) { return game.source == source; });
	};
	Logger::info("Discovered launcher titles: GOG=" + std::to_string(count(GameSource::Gog)) +
		     ", Ubisoft=" + std::to_string(count(GameSource::Ubisoft)) +
		     ", EA app=" + std::to_string(count(GameSource::EaApp)) +
		     ", Battle.net=" + std::to_string(count(GameSource::BattleNet)));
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
			fs::path loc_path = to_path(install_loc); // L-12: manifest JSON is UTF-8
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

const CatalogGameEntry *GameCatalog::find_installed_game(const std::wstring &norm_path,
							  const std::string &lower_exe) const
{
	// 1. Manual custom games win, then Steam, Epic and the other launchers (D-01b).
	const auto exe_or_dir = [&](const CatalogGameEntry &g) {
		return has_exe(g, lower_exe) || is_inside(norm_path, g.install_dir);
	};
	if (const auto *game = find_game(manual_games_, exe_or_dir)) return game;
	const auto in_dir = [&](const CatalogGameEntry &g) { return is_inside(norm_path, g.install_dir); };
	if (const auto *game = find_game(steam_games_, in_dir)) return game;
	if (const auto *game = find_game(epic_games_, exe_or_dir)) return game;
	return find_game(launcher_games_, exe_or_dir);
}

// A registered package is not enough: its game config must name this executable.
const CatalogGameEntry *GameCatalog::find_packaged_game(const std::wstring &exe_path, const std::wstring &norm_path,
							 std::string_view package_family) const
{
	if (logic::package_identity_name(package_family).empty() || exe_path.empty()) {
		return nullptr;
	}
	const std::wstring key = norm_path + L"\n" + std::wstring(package_family.begin(), package_family.end());
	auto match = xbox_matches_.find(key);
	if (match == xbox_matches_.end()) {
		if (xbox_matches_.size() >= 128) xbox_matches_.clear();
		match = xbox_matches_.emplace(key, match_packaged_game(exe_path, package_family)).first;
	}
	return match->second ? &*match->second : nullptr;
}

bool GameCatalog::match_game(const std::wstring &exe_path,
                            const std::string &exe_name,
                            const std::string &window_title,
                            GameIdentity &out_identity,
                            std::string_view package_family) const
{
	// Exclusions take precedence
	if (is_excluded(exe_path, exe_name)) {
		return false;
	}

	const std::string lower_exe = to_lower_utf8(exe_name);
	const std::wstring norm_path = normalize_path(exe_path);
	std::lock_guard<std::mutex> lock(mutex_);

	if (const auto *game = find_installed_game(norm_path, lower_exe)) {
		assign_identity(*game, out_identity);
		return true;
	}

	if (const auto *game = find_packaged_game(exe_path, norm_path, package_family)) {
		assign_identity(*game, out_identity);
		if (out_identity.game_name.empty()) {
			out_identity.game_name = !window_title.empty()
							 ? window_title
							 : std::string(logic::package_identity_name(package_family));
		}
		return true;
	}

	// Known games list
	const auto *known = find_game(known_games_, [&](const CatalogGameEntry &g) { return g.exe_name == lower_exe; });
	// D-02: javaw.exe is used by many Java tools; only Minecraft windows count.
	const bool other_java = lower_exe == "javaw.exe" && to_lower_utf8(window_title).rfind("minecraft", 0) != 0;
	if (!known || other_java) {
		return false;
	}
	assign_identity(*known, out_identity);
	out_identity.source = GameSource::KnownList;
	return true;
}

size_t GameCatalog::total_game_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return steam_games_.size() + epic_games_.size() + launcher_games_.size() + manual_games_.size() + known_games_.size();
}

} // namespace playtape
