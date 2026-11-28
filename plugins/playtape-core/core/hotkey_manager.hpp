#pragma once

#include <obs.h>
#include <obs-hotkey.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <mutex>

namespace playtape::core {

enum class PlayTapeHotkeyId {
	SaveReplay = 0,
	ToggleReplay = 1,
	TogglePreview = 2,
	ToggleMicMute = 3,
	PushToTalk = 4,
	PushToMute = 5,
	ToggleRecording = 6,
	SaveShortReplay = 7, // UX-07a: save only the last N seconds
	MarkMoment = 8,      // UX-13: remember "this moment" for the next saved clip
	Count = 9
};

inline const char *hotkey_id_to_action_name(PlayTapeHotkeyId id)
{
	switch (id) {
	case PlayTapeHotkeyId::SaveReplay:
		return "SaveReplay";
	case PlayTapeHotkeyId::ToggleReplay:
		return "ToggleReplay";
	case PlayTapeHotkeyId::TogglePreview:
		return "TogglePreview";
	case PlayTapeHotkeyId::ToggleMicMute:
		return "ToggleMicMute";
	case PlayTapeHotkeyId::PushToTalk:
		return "PushToTalk";
	case PlayTapeHotkeyId::PushToMute:
		return "PushToMute";
	case PlayTapeHotkeyId::ToggleRecording:
		return "ToggleRecording";
	case PlayTapeHotkeyId::SaveShortReplay:
		return "SaveShortReplay";
	case PlayTapeHotkeyId::MarkMoment:
		return "MarkMoment";
	default:
		return "Unknown";
	}
}

inline PlayTapeHotkeyId hotkey_id_from_action_name(const std::string &name)
{
	if (name == "SaveReplay") return PlayTapeHotkeyId::SaveReplay;
	if (name == "ToggleReplay") return PlayTapeHotkeyId::ToggleReplay;
	if (name == "TogglePreview") return PlayTapeHotkeyId::TogglePreview;
	if (name == "ToggleMicMute") return PlayTapeHotkeyId::ToggleMicMute;
	if (name == "PushToTalk") return PlayTapeHotkeyId::PushToTalk;
	if (name == "PushToMute") return PlayTapeHotkeyId::PushToMute;
	if (name == "ToggleRecording") return PlayTapeHotkeyId::ToggleRecording;
	if (name == "SaveShortReplay") return PlayTapeHotkeyId::SaveShortReplay;
	if (name == "MarkMoment") return PlayTapeHotkeyId::MarkMoment;
	return PlayTapeHotkeyId::SaveReplay;
}

struct HotkeyDefinition {
	PlayTapeHotkeyId id;
	std::string action_name;
	std::string obs_name;
	std::string display_name;
	std::string default_combo;
	std::string current_combo;
	obs_hotkey_id obs_id = OBS_INVALID_HOTKEY_ID;
	bool is_push_to_action = false;
};

using HotkeyChangeListener = std::function<void(PlayTapeHotkeyId id, const std::string &new_combo)>;

class HotkeyManager {
public:
	static HotkeyManager &instance();

	bool initialize();
	void shutdown();
	bool is_initialized() const { return initialized_; }

	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }

	std::vector<HotkeyDefinition> get_all_hotkeys() const;
	std::string get_hotkey_combo(PlayTapeHotkeyId id) const;
	std::string get_default_combo(PlayTapeHotkeyId id) const;

	bool set_hotkey_combo(PlayTapeHotkeyId id, const std::string &combo_str);
	bool clear_hotkey(PlayTapeHotkeyId id);
	bool reset_to_default(PlayTapeHotkeyId id);

	bool check_conflict(PlayTapeHotkeyId id, const std::string &combo_str, PlayTapeHotkeyId &conflicting_id) const;

	// Helper string <-> obs_key_combination conversion
	static obs_key_combination_t parse_combo(const std::string &str);
	static std::string format_combo(obs_key_combination_t combo);
	static std::string normalize_combo_string(const std::string &str);

	void add_listener(void *subscriber, HotkeyChangeListener listener);
	void remove_listener(void *subscriber);

	// Direct trigger for testing / programmatic invocation
	void trigger_hotkey(PlayTapeHotkeyId id, bool pressed);

private:
	HotkeyManager();
	~HotkeyManager();

	void init_definitions();
	void apply_binding(HotkeyDefinition &def);
	void notify_listeners(PlayTapeHotkeyId id, const std::string &combo);

	static void on_obs_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);

	bool initialized_ = false;
	bool test_mode_ = false;
	mutable std::recursive_mutex mutex_;

	std::vector<HotkeyDefinition> definitions_;
	std::unordered_map<void *, HotkeyChangeListener> listeners_;
};

} // namespace playtape::core
