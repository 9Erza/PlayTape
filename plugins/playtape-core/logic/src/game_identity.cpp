#include "playtape/logic/game_identity.hpp"

#include <sstream>
#include <iomanip>

namespace playtape {

const char *game_source_to_string(GameSource source)
{
	switch (source) {
	case GameSource::KnownList:
		return "KnownList";
	case GameSource::Steam:
		return "Steam";
	case GameSource::EpicGames:
		return "EpicGames";
	case GameSource::ManualCustom:
		return "Manual";
	case GameSource::UnknownCandidate:
		return "Candidate";
	case GameSource::Gog:
		return "GOG";
	case GameSource::Ubisoft:
		return "Ubisoft";
	case GameSource::EaApp:
		return "EAApp";
	case GameSource::BattleNet:
		return "BattleNet";
	case GameSource::Xbox:
		return "Xbox";
	case GameSource::None:
	default:
		return "None";
	}
}

const char *game_source_to_locale_key(GameSource source)
{
	switch (source) {
	case GameSource::KnownList:
		return "PlayTape.GameSource.KnownList";
	case GameSource::Steam:
		return "PlayTape.GameSource.Steam";
	case GameSource::EpicGames:
		return "PlayTape.GameSource.EpicGames";
	case GameSource::ManualCustom:
		return "PlayTape.GameSource.Manual";
	case GameSource::UnknownCandidate:
		return "PlayTape.GameSource.Candidate";
	case GameSource::Gog:
		return "PlayTape.GameSource.Gog";
	case GameSource::Ubisoft:
		return "PlayTape.GameSource.Ubisoft";
	case GameSource::EaApp:
		return "PlayTape.GameSource.EaApp";
	case GameSource::BattleNet:
		return "PlayTape.GameSource.BattleNet";
	case GameSource::Xbox:
		return "PlayTape.GameSource.Xbox";
	case GameSource::None:
	default:
		return "PlayTape.GameSource.None";
	}
}

std::string GameIdentity::to_string() const
{
	if (!is_valid()) {
		return "[GameIdentity: None]";
	}

	std::ostringstream ss;
	ss << "[GameIdentity: name='" << game_name << "', exe='" << exe_name
	   << "', pid=" << pid << ", source=" << game_source_to_string(source);
	if (!extra_id.empty()) {
		ss << ", id=" << extra_id;
	}
	ss << "]";
	return ss.str();
}

} // namespace playtape
