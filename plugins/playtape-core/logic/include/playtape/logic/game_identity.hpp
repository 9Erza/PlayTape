#pragma once

#include <string>
#include <cstdint>

namespace playtape {

enum class GameSource {
	None,
	KnownList,
	Steam,
	EpicGames,
	ManualCustom,
	UnknownCandidate,
	Gog,    // D-01b: GOG Galaxy / GOG installers (registry)
	Ubisoft, // D-01b: Ubisoft Connect (registry)
	EaApp,
	BattleNet,
	Xbox
};

const char *game_source_to_string(GameSource source);
const char *game_source_to_locale_key(GameSource source);

struct GameIdentity {
	uint32_t pid = 0;
	uint64_t creation_time = 0; // Windows FILETIME encoded as uint64_t for PID reuse protection
	std::wstring exe_path;
	std::string exe_name;
	std::string game_name;
	std::string window_title;
	std::string window_class;
	uintptr_t window_handle = 0;
	GameSource source = GameSource::None;
	std::string extra_id; // e.g. Steam AppID or Epic Game AppName

	bool is_valid() const
	{
		return pid != 0 && !exe_name.empty();
	}

	bool matches_process(uint32_t check_pid, uint64_t check_creation_time) const
	{
		if (pid != check_pid) {
			return false;
		}
		if (creation_time != 0 && check_creation_time != 0 && creation_time != check_creation_time) {
			return false;
		}
		return true;
	}

	bool operator==(const GameIdentity &other) const
	{
		return pid == other.pid && creation_time == other.creation_time && exe_name == other.exe_name &&
		       source == other.source && game_name == other.game_name;
	}

	bool operator!=(const GameIdentity &other) const
	{
		return !(*this == other);
	}

	void clear()
	{
		pid = 0;
		creation_time = 0;
		exe_path.clear();
		exe_name.clear();
		game_name.clear();
		window_title.clear();
		window_class.clear();
		window_handle = 0;
		source = GameSource::None;
		extra_id.clear();
	}

	std::string to_string() const;
};

} // namespace playtape
