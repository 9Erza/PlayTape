#include "game_profile_storage.hpp"

#include "path_utils.hpp"

#include <obs.h>

#include <filesystem>
#include <memory>

namespace playtape::core {

namespace {

namespace fs = std::filesystem;

struct DataRelease {
	void operator()(obs_data_t *data) const { obs_data_release(data); }
};
struct ArrayRelease {
	void operator()(obs_data_array_t *array) const { obs_data_array_release(array); }
};
using DataPtr = std::unique_ptr<obs_data_t, DataRelease>;
using ArrayPtr = std::unique_ptr<obs_data_array_t, ArrayRelease>;

float read_float(obs_data_t *item, const char *key, float fallback)
{
	return obs_data_has_user_value(item, key) ? static_cast<float>(obs_data_get_double(item, key)) : fallback;
}

int read_int(obs_data_t *item, const char *key)
{
	return static_cast<int>(obs_data_get_int(item, key));
}

void read_identity(obs_data_t *item, GameProfile &p)
{
	p.profile_id = obs_data_get_string(item, "profile_id");
	p.game_name = obs_data_get_string(item, "game_name");
	p.exe_name = obs_data_get_string(item, "exe_name");
	p.install_dir = obs_data_get_string(item, "install_dir");
	p.scene_name = obs_data_get_string(item, "scene_name");
	p.notes = obs_data_get_string(item, "notes");
	p.created_at = obs_data_get_int(item, "created_at");
	p.updated_at = obs_data_get_int(item, "updated_at");
}

void read_capture(obs_data_t *item, GameProfile &p)
{
	p.replay_seconds = static_cast<uint32_t>(obs_data_get_int(item, "replay_seconds"));
	p.capture_method = capture_method_from_string(obs_data_get_string(item, "capture_method"));
	p.active_capture_method =
		obs_data_has_user_value(item, "active_capture_method")
			? capture_method_from_string(obs_data_get_string(item, "active_capture_method"))
			: p.capture_method;
	p.manual_override = obs_data_get_bool(item, "manual_override");
	p.is_pinned = obs_data_get_bool(item, "is_pinned");
}

void read_framing(obs_data_t *item, GameProfile &p)
{
	p.aspect_ratio_mode = aspect_ratio_mode_from_string(obs_data_get_string(item, "aspect_ratio_mode"));
	p.crop_left = read_int(item, "crop_left");
	p.crop_top = read_int(item, "crop_top");
	p.crop_right = read_int(item, "crop_right");
	p.crop_bottom = read_int(item, "crop_bottom");
	p.auto_fit_mode = !obs_data_has_user_value(item, "auto_fit_mode") || obs_data_get_bool(item, "auto_fit_mode");
}

void read_audio(obs_data_t *item, GameProfile &p)
{
	p.game_audio_volume = read_float(item, "game_audio_volume", 1.0f);
	p.game_audio_muted = obs_data_get_bool(item, "game_audio_muted");
	p.mic_enabled_override = obs_data_get_bool(item, "mic_enabled_override");
	p.mic_enabled = obs_data_get_bool(item, "mic_enabled");
	p.mic_volume_override = read_float(item, "mic_volume_override", -1.0f);
	p.system_audio_enabled = obs_data_get_bool(item, "system_audio_enabled");
}

GameProfile read_profile(obs_data_t *item)
{
	GameProfile profile;
	read_identity(item, profile);
	read_capture(item, profile);
	read_framing(item, profile);
	read_audio(item, profile);
	return profile;
}

void write_identity(obs_data_t *item, const GameProfile &p)
{
	obs_data_set_string(item, "profile_id", p.profile_id.c_str());
	obs_data_set_string(item, "game_name", p.game_name.c_str());
	obs_data_set_string(item, "exe_name", p.exe_name.c_str());
	obs_data_set_string(item, "install_dir", p.install_dir.c_str());
	obs_data_set_string(item, "scene_name", p.scene_name.c_str());
	obs_data_set_string(item, "notes", p.notes.c_str());
	obs_data_set_int(item, "created_at", p.created_at);
	obs_data_set_int(item, "updated_at", p.updated_at);
}

void write_capture(obs_data_t *item, const GameProfile &p)
{
	obs_data_set_int(item, "replay_seconds", p.replay_seconds);
	obs_data_set_string(item, "capture_method", capture_method_to_string(p.capture_method));
	obs_data_set_string(item, "active_capture_method", capture_method_to_string(p.active_capture_method));
	obs_data_set_bool(item, "manual_override", p.manual_override);
	obs_data_set_bool(item, "is_pinned", p.is_pinned);
}

void write_framing(obs_data_t *item, const GameProfile &p)
{
	obs_data_set_string(item, "aspect_ratio_mode", aspect_ratio_mode_to_string(p.aspect_ratio_mode));
	obs_data_set_int(item, "crop_left", p.crop_left);
	obs_data_set_int(item, "crop_top", p.crop_top);
	obs_data_set_int(item, "crop_right", p.crop_right);
	obs_data_set_int(item, "crop_bottom", p.crop_bottom);
	obs_data_set_bool(item, "auto_fit_mode", p.auto_fit_mode);
}

void write_audio(obs_data_t *item, const GameProfile &p)
{
	obs_data_set_double(item, "game_audio_volume", p.game_audio_volume);
	obs_data_set_bool(item, "game_audio_muted", p.game_audio_muted);
	obs_data_set_bool(item, "mic_enabled_override", p.mic_enabled_override);
	obs_data_set_bool(item, "mic_enabled", p.mic_enabled);
	obs_data_set_double(item, "mic_volume_override", p.mic_volume_override);
	obs_data_set_bool(item, "system_audio_enabled", p.system_audio_enabled);
}

DataPtr serialize(const std::string &active_id, const ProfileMap &profiles)
{
	DataPtr data(obs_data_create());
	obs_data_set_string(data.get(), "active_profile_id", active_id.c_str());
	ArrayPtr array(obs_data_array_create());
	for (const auto &[id, profile] : profiles) {
		DataPtr item(obs_data_create());
		write_identity(item.get(), profile);
		write_capture(item.get(), profile);
		write_framing(item.get(), profile);
		write_audio(item.get(), profile);
		obs_data_array_push_back(array.get(), item.get());
	}
	obs_data_set_array(data.get(), "profiles", array.get());
	return data;
}

// Early builds keyed Counter-Strike 2 by exe name; the Steam id is the stable one.
bool migrate_legacy_id(GameProfile &profile)
{
	const bool legacy_cs2 = profile.exe_name == "cs2.exe" && profile.profile_id.rfind("steam:", 0) != 0;
	if (profile.profile_id != "exe:cs2.exe" && !legacy_cs2) {
		return false;
	}
	profile.profile_id = "steam:730";
	return true;
}

std::string readable_copy(const std::string &path)
{
	const std::string tmp = path + ".tmp";
	std::error_code ec;
	if (!fs::exists(to_path(path), ec) && fs::exists(to_path(tmp), ec)) {
		return tmp;
	}
	return path;
}

bool save_json(obs_data_t *data, const std::string &path)
{
	return obs_data_save_json_safe(data, path.c_str(), "tmp", "bak");
}

} // namespace

StoredProfiles read_profiles(const std::string &path)
{
	StoredProfiles stored;
	DataPtr data(obs_data_create_from_json_file(readable_copy(path).c_str()));
	if (!data) {
		return stored;
	}
	stored.active_id = obs_data_get_string(data.get(), "active_profile_id");

	ArrayPtr array(obs_data_get_array(data.get(), "profiles"));
	const size_t count = array ? obs_data_array_count(array.get()) : 0;
	for (size_t i = 0; i < count; ++i) {
		DataPtr item(obs_data_array_item(array.get(), i));
		GameProfile profile = read_profile(item.get());
		stored.migrated |= migrate_legacy_id(profile);
		if (!profile.profile_id.empty()) {
			stored.profiles[profile.profile_id] = profile;
		}
	}
	return stored;
}

bool write_profiles(const std::string &path, const std::string &active_id, const ProfileMap &profiles)
{
	const DataPtr data = serialize(active_id, profiles);

	// Atomic save via a temporary file, direct write as the fallback.
	const std::string tmp = path + ".tmp";
	if (save_json(data.get(), tmp)) {
		std::error_code ec;
		fs::rename(to_path(tmp), to_path(path), ec);
		if (!ec) {
			return true;
		}
	}
	return save_json(data.get(), path);
}

} // namespace playtape::core
