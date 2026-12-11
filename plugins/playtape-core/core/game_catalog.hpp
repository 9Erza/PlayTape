#pragma once

#include "game_identity.hpp"

#include <string>
#include <string_view>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <optional>

namespace playtape {

struct CatalogGameEntry {
	std::string name;
	std::string exe_name;     // Lowercase filename if known, or empty if matching whole folder
	std::wstring install_dir; // Normalized lowercase path (e.g. L"c:/games/steam/steamapps/common/game")
	GameSource source = GameSource::None;
	std::string extra_id;     // Steam AppID or Epic AppName
};

class GameCatalog {
public:
	GameCatalog();
	~GameCatalog() = default;

	void initialize();
	void refresh_all();

	// Exclusions
	bool is_excluded(const std::wstring &exe_path, const std::string &exe_name) const;
	void add_custom_exclusion(const std::string &exe_name_or_path);
	void clear_custom_exclusions();

	// Providers
	// steam_root overrides the registry lookup (tests only).
	bool refresh_steam_games(const std::wstring &steam_root = {});
	bool refresh_epic_games();
	bool refresh_registry_launchers();

	// Custom / Manual games
	void add_manual_game(const std::string &name, const std::wstring &path_or_dir, const std::string &exe_name = "");

	// Matching
	bool match_game(const std::wstring &exe_path,
	                const std::string &exe_name,
	                const std::string &window_title,
	                GameIdentity &out_identity,
	                std::string_view package_family = {}) const;

	size_t total_game_count() const;

	static std::wstring normalize_path(const std::wstring &path);
	static std::string to_lower_utf8(std::string_view str);

private:
	void load_built_in_exclusions();
	void load_built_in_known_games();

	// Both expect mutex_ to be held.
	const CatalogGameEntry *find_installed_game(const std::wstring &norm_path, const std::string &lower_exe) const;
	const CatalogGameEntry *find_packaged_game(const std::wstring &exe_path, const std::wstring &norm_path,
	                                           std::string_view package_family) const;

	mutable std::mutex mutex_;
	std::unordered_set<std::string> built_in_exclusions_;
	std::unordered_set<std::string> custom_exclusions_;

	std::vector<CatalogGameEntry> steam_games_;
	std::vector<CatalogGameEntry> epic_games_;
	std::vector<CatalogGameEntry> manual_games_;
	std::vector<CatalogGameEntry> launcher_games_; // D-01b
	mutable std::unordered_map<std::wstring, std::optional<CatalogGameEntry>> xbox_matches_;
	std::vector<CatalogGameEntry> known_games_;
};

} // namespace playtape
