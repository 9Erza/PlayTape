#include "hotkey_manager.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "core_text.hpp"
#include "encoder_manager.hpp"
#include "replay_controller.hpp"
#include "notification_manager.hpp"
#include "audio_manager.hpp"
#include "diagnostics_service.hpp"
#include "main_thread.hpp"
#include "frontend/obs_frontend_gateway.hpp"
#include "frontend/playtape_workspace.hpp"

#include <obs-interaction.h>
#include <algorithm>
#include <sstream>
#include <cctype>

namespace playtape::core {

namespace {

std::string trim_str(const std::string &s)
{
	auto start = s.find_first_not_of(" \t\r\n");
	if (start == std::string::npos) return "";
	auto end = s.find_last_not_of(" \t\r\n");
	return s.substr(start, end - start + 1);
}

std::string to_upper_str(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::toupper(c); });
	return s;
}

} // namespace

HotkeyManager &HotkeyManager::instance()
{
	static HotkeyManager s_instance;
	return s_instance;
}

HotkeyManager::HotkeyManager()
{
	init_definitions();
}

HotkeyManager::~HotkeyManager()
{
	shutdown();
}

void HotkeyManager::init_definitions()
{
	definitions_.clear();

	definitions_.push_back({
		PlayTapeHotkeyId::SaveReplay,
		"SaveReplay",
		"PlayTape.SaveReplay",
		"Zapisz powtórkę",
		"F8",
		"F8",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::ToggleReplay,
		"ToggleReplay",
		"PlayTape.ToggleReplay",
		"Włącz/wyłącz Replay Buffer",
		"Ctrl+Shift+S",
		"Ctrl+Shift+S",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::TogglePreview,
		"TogglePreview",
		"PlayTape.TogglePreview",
		"Włącz/wyłącz podgląd",
		"Ctrl+Shift+P",
		"Ctrl+Shift+P",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::ToggleMicMute,
		"ToggleMicMute",
		"PlayTape.ToggleMicMute",
		"Wycisz/przywróć mikrofon",
		"Ctrl+Shift+M",
		"Ctrl+Shift+M",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::PushToTalk,
		"PushToTalk",
		"PlayTape.PushToTalk",
		"Push-to-Talk (Naciśnij, aby mówić)",
		"",
		"",
		OBS_INVALID_HOTKEY_ID,
		true
	});

	definitions_.push_back({
		PlayTapeHotkeyId::PushToMute,
		"PushToMute",
		"PlayTape.PushToMute",
		"Push-to-Mute (Naciśnij, aby wyciszyć)",
		"",
		"",
		OBS_INVALID_HOTKEY_ID,
		true
	});

	definitions_.push_back({
		PlayTapeHotkeyId::ToggleRecording,
		"ToggleRecording",
		"PlayTape.ToggleRecording",
		"Rozpocznij/zatrzymaj pełne nagrywanie",
		"Ctrl+Shift+R",
		"Ctrl+Shift+R",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::SaveShortReplay,
		"SaveShortReplay",
		"PlayTape.SaveShortReplay",
		"Zapisz krótki klip (ostatnie sekundy)",
		"Shift+F8",
		"Shift+F8",
		OBS_INVALID_HOTKEY_ID,
		false
	});

	definitions_.push_back({
		PlayTapeHotkeyId::MarkMoment,
		"MarkMoment",
		"PlayTape.MarkMoment",
		"Oznacz moment (znacznik w następnym klipie)",
		"Ctrl+F8",
		"Ctrl+F8",
		OBS_INVALID_HOTKEY_ID,
		false
	});
}

bool HotkeyManager::initialize()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing PlayTape HotkeyManager...");

	// Load user bindings from ConfigData
	const auto &saved_hotkeys = Config::instance().data().hotkeys;

	for (auto &def : definitions_) {
		auto it = saved_hotkeys.find(def.action_name);
		if (it != saved_hotkeys.end()) {
			def.current_combo = it->second;
		} else {
			def.current_combo = def.default_combo;
		}

		if (!test_mode_) {
			def.obs_id = obs_hotkey_register_frontend(
				def.obs_name.c_str(),
				def.display_name.c_str(),
				on_obs_hotkey,
				reinterpret_cast<void *>(static_cast<uintptr_t>(def.id))
			);

			apply_binding(def);
		}
	}

	initialized_ = true;
	Logger::info("PlayTape HotkeyManager initialized with " + std::to_string(definitions_.size()) + " hotkeys.");
	return true;
}

void HotkeyManager::shutdown()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!initialized_) {
		return;
	}

	Logger::info("Shutting down PlayTape HotkeyManager...");

	if (!test_mode_) {
		for (auto &def : definitions_) {
			if (def.obs_id != OBS_INVALID_HOTKEY_ID) {
				obs_hotkey_unregister(def.obs_id);
				def.obs_id = OBS_INVALID_HOTKEY_ID;
			}
		}
	}

	listeners_.clear();
	initialized_ = false;
}

void HotkeyManager::apply_binding(HotkeyDefinition &def)
{
	if (test_mode_ || def.obs_id == OBS_INVALID_HOTKEY_ID) {
		return;
	}

	if (def.current_combo.empty()) {
		obs_hotkey_load_bindings(def.obs_id, nullptr, 0);
		Logger::debug("Unbound hotkey '" + def.action_name + "'");
		return;
	}

	obs_key_combination_t combo = parse_combo(def.current_combo);
	if (combo.key != OBS_KEY_NONE) {
		obs_hotkey_load_bindings(def.obs_id, &combo, 1);
		Logger::info("Bound hotkey '" + def.action_name + "' to [" + def.current_combo + "]");
	} else {
		obs_hotkey_load_bindings(def.obs_id, nullptr, 0);
		Logger::warning("Invalid combo for hotkey '" + def.action_name + "': " + def.current_combo);
	}
}

std::vector<HotkeyDefinition> HotkeyManager::get_all_hotkeys() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return definitions_;
}

std::string HotkeyManager::get_hotkey_combo(PlayTapeHotkeyId id) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	for (const auto &def : definitions_) {
		if (def.id == id) {
			return def.current_combo;
		}
	}
	return "";
}

std::string HotkeyManager::get_default_combo(PlayTapeHotkeyId id) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	for (const auto &def : definitions_) {
		if (def.id == id) {
			return def.default_combo;
		}
	}
	return "";
}

bool HotkeyManager::check_conflict(PlayTapeHotkeyId id, const std::string &combo_str, PlayTapeHotkeyId &conflicting_id) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	std::string norm = normalize_combo_string(combo_str);
	if (norm.empty()) {
		return false; // Empty combo never conflicts
	}

	for (const auto &def : definitions_) {
		if (def.id != id && !def.current_combo.empty()) {
			if (normalize_combo_string(def.current_combo) == norm) {
				conflicting_id = def.id;
				return true;
			}
		}
	}
	return false;
}

bool HotkeyManager::set_hotkey_combo(PlayTapeHotkeyId id, const std::string &combo_str)
{
	std::string norm = normalize_combo_string(combo_str);
	bool found = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		PlayTapeHotkeyId conflict_id;
		if (!norm.empty() && check_conflict(id, norm, conflict_id)) {
			Logger::warning("Hotkey conflict: [" + norm + "] already assigned to another action.");
			return false;
		}

		for (auto &def : definitions_) {
			if (def.id == id) {
				def.current_combo = norm;
				Config::instance().data().hotkeys[def.action_name] = norm;
				Config::instance().save();

				apply_binding(def);
				found = true;
				break;
			}
		}
	}

	if (found) {
		notify_listeners(id, norm);
		return true;
	}
	return false;
}

bool HotkeyManager::clear_hotkey(PlayTapeHotkeyId id)
{
	return set_hotkey_combo(id, "");
}

bool HotkeyManager::reset_to_default(PlayTapeHotkeyId id)
{
	std::string default_combo;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		for (const auto &def : definitions_) {
			if (def.id == id) {
				default_combo = def.default_combo;
				break;
			}
		}
	}
	return set_hotkey_combo(id, default_combo);
}

void HotkeyManager::add_listener(void *subscriber, HotkeyChangeListener listener)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	listeners_[subscriber] = std::move(listener);
}

void HotkeyManager::remove_listener(void *subscriber)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	listeners_.erase(subscriber);
}

void HotkeyManager::notify_listeners(PlayTapeHotkeyId id, const std::string &combo)
{
	std::unordered_map<void *, HotkeyChangeListener> callbacks_copy;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		callbacks_copy = listeners_;
	}
	for (const auto &[key, cb] : callbacks_copy) {
		if (cb) {
			cb(id, combo);
		}
	}
}

void HotkeyManager::on_obs_hotkey(void *data, obs_hotkey_id /*id*/, obs_hotkey_t * /*hotkey*/, bool pressed)
{
	auto id = static_cast<PlayTapeHotkeyId>(reinterpret_cast<uintptr_t>(data));
	// R-04: OBS calls hotkeys on its hotkey thread; core services run on the main thread.
	core::post_to_main([id, pressed]() { instance().trigger_hotkey(id, pressed); });
}

void HotkeyManager::trigger_hotkey(PlayTapeHotkeyId id, bool pressed)
{
	std::string op_id = "hk_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
	DiagnosticsService::instance().info("hotkey", "trigger",
		std::string(hotkey_id_to_action_name(id)) + (pressed ? " PRESSED" : " RELEASED"), op_id);

	switch (id) {
	case PlayTapeHotkeyId::SaveReplay:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: SaveReplay (F8/configured)");
			ReplayController::instance().RequestSaveReplay("hotkey");
		}
		break;

	case PlayTapeHotkeyId::SaveShortReplay:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: SaveShortReplay");
			ReplayController::instance().request_short_save(Config::instance().data().short_clip_seconds);
		}
		break;

	case PlayTapeHotkeyId::MarkMoment:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: MarkMoment");
			ReplayController::instance().mark_moment();
			NotificationManager::instance().request_marked_toast();
		}
		break;

	case PlayTapeHotkeyId::ToggleReplay:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: ToggleReplay");
			auto &rc = ReplayController::instance();
			if (rc.state() == ReplayState::Buffering || rc.state() == ReplayState::ExternallyControlled) {
				rc.stop_replay(true);
			} else {
				rc.start_replay(ReplayOwnership::PlayTapeManual);
			}
		}
		break;

	case PlayTapeHotkeyId::TogglePreview:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: TogglePreview");
			if (auto *workspace = frontend::PlayTapeWorkspace::instance();
			    workspace && !workspace->isHidden()) {
				workspace->set_preview_display_enabled(!workspace->is_preview_display_enabled());
			}
		}
		break;

	case PlayTapeHotkeyId::ToggleMicMute:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: ToggleMicMute");
			AudioManager::instance().set_mic_muted(!AudioManager::instance().is_mic_muted());
		}
		break;

	case PlayTapeHotkeyId::PushToTalk:
		Logger::debug(std::string("[Hotkey] PushToTalk: ") + (pressed ? "PRESSED" : "RELEASED"));
		AudioManager::instance().handle_mic_hotkey_event(pressed);
		break;

	case PlayTapeHotkeyId::PushToMute:
		Logger::debug(std::string("[Hotkey] PushToMute: ") + (pressed ? "PRESSED" : "RELEASED"));
		AudioManager::instance().handle_mic_hotkey_event(pressed);
		break;

	case PlayTapeHotkeyId::ToggleRecording:
		if (pressed) {
			Logger::info("[Hotkey] Triggered: ToggleRecording");
			if (!test_mode_) {
				if (obs_frontend_recording_active()) {
					obs_frontend_recording_stop();
				} else if (EncoderManager::instance().hardware_recording_configured()) {
					obs_frontend_recording_start();
				} else {
					const auto message = core_text("PlayTape.Encoder.HardwareRequired",
						"Nagrywanie wymaga dostępnego enkodera sprzętowego. Sprawdź sterownik karty graficznej.");
					Logger::warning(message);
					NotificationManager::instance().notify_output_error(QString::fromStdString(message));
				}
			}
		}
		break;

	default:
		break;
	}
}

// Key combination string <-> obs_key_combination conversion
obs_key_combination_t HotkeyManager::parse_combo(const std::string &str)
{
	obs_key_combination_t combo = {0, OBS_KEY_NONE};
	std::string clean = trim_str(str);
	if (clean.empty()) {
		return combo;
	}

	std::stringstream ss(clean);
	std::string token;
	while (std::getline(ss, token, '+')) {
		token = trim_str(token);
		std::string upper = to_upper_str(token);

		if (upper == "CTRL" || upper == "CONTROL") {
			combo.modifiers |= INTERACT_CONTROL_KEY;
		} else if (upper == "ALT") {
			combo.modifiers |= INTERACT_ALT_KEY;
		} else if (upper == "SHIFT") {
			combo.modifiers |= INTERACT_SHIFT_KEY;
		} else if (upper == "WIN" || upper == "CMD" || upper == "COMMAND" || upper == "META") {
			combo.modifiers |= INTERACT_COMMAND_KEY;
		} else {
			// Parse key
			if (upper.length() >= 2 && upper[0] == 'F') {
				try {
					int f_num = std::stoi(upper.substr(1));
					if (f_num >= 1 && f_num <= 24) {
						combo.key = static_cast<obs_key_t>(OBS_KEY_F1 + (f_num - 1));
						continue;
					}
				} catch (...) {}
			}

			// Numpad support: NUM0..NUM9, NUMPAD0..NUMPAD9, NUM 0..9, NUMPAD 0..9
			if (upper.rfind("NUMPAD", 0) == 0 || upper.rfind("NUM", 0) == 0) {
				std::string sub = (upper.rfind("NUMPAD", 0) == 0) ? upper.substr(6) : upper.substr(3);
				sub = trim_str(sub);
				if (sub.length() == 1 && sub[0] >= '0' && sub[0] <= '9') {
					combo.key = static_cast<obs_key_t>(OBS_KEY_NUM0 + (sub[0] - '0'));
					continue;
				}
			}

			if (upper.length() == 1 && upper[0] >= 'A' && upper[0] <= 'Z') {
				combo.key = static_cast<obs_key_t>(OBS_KEY_A + (upper[0] - 'A'));
			} else if (upper.length() == 1 && upper[0] >= '0' && upper[0] <= '9') {
				combo.key = static_cast<obs_key_t>(OBS_KEY_0 + (upper[0] - '0'));
			} else if (upper == "SPACE") {
				combo.key = OBS_KEY_SPACE;
			} else if (upper == "RETURN" || upper == "ENTER") {
				combo.key = OBS_KEY_RETURN;
			} else if (upper == "ESC" || upper == "ESCAPE") {
				combo.key = OBS_KEY_ESCAPE;
			} else if (upper == "TAB") {
				combo.key = OBS_KEY_TAB;
			} else if (upper == "BACKSPACE") {
				combo.key = OBS_KEY_BACKSPACE;
			} else if (upper == "INSERT") {
				combo.key = OBS_KEY_INSERT;
			} else if (upper == "DELETE" || upper == "DEL") {
				combo.key = OBS_KEY_DELETE;
			} else if (upper == "HOME") {
				combo.key = OBS_KEY_HOME;
			} else if (upper == "END") {
				combo.key = OBS_KEY_END;
			} else if (upper == "PAGEUP" || upper == "PGUP") {
				combo.key = OBS_KEY_PAGEUP;
			} else if (upper == "PAGEDOWN" || upper == "PGDN") {
				combo.key = OBS_KEY_PAGEDOWN;
			} else if (upper == "UP") {
				combo.key = OBS_KEY_UP;
			} else if (upper == "DOWN") {
				combo.key = OBS_KEY_DOWN;
			} else if (upper == "LEFT") {
				combo.key = OBS_KEY_LEFT;
			} else if (upper == "RIGHT") {
				combo.key = OBS_KEY_RIGHT;
			}
		}
	}

	return combo;
}

std::string HotkeyManager::format_combo(obs_key_combination_t combo)
{
	if (combo.key == OBS_KEY_NONE) {
		return "";
	}

	std::string result;
	if (combo.modifiers & INTERACT_CONTROL_KEY) result += "Ctrl+";
	if (combo.modifiers & INTERACT_ALT_KEY) result += "Alt+";
	if (combo.modifiers & INTERACT_SHIFT_KEY) result += "Shift+";
	if (combo.modifiers & INTERACT_COMMAND_KEY) result += "Win+";

	if (combo.key >= OBS_KEY_F1 && combo.key <= OBS_KEY_F24) {
		int f_num = (combo.key - OBS_KEY_F1) + 1;
		result += "F" + std::to_string(f_num);
	} else if (combo.key >= OBS_KEY_A && combo.key <= OBS_KEY_Z) {
		char c = static_cast<char>('A' + (combo.key - OBS_KEY_A));
		result += c;
	} else if (combo.key >= OBS_KEY_0 && combo.key <= OBS_KEY_9) {
		char c = static_cast<char>('0' + (combo.key - OBS_KEY_0));
		result += c;
	} else if (combo.key >= OBS_KEY_NUM0 && combo.key <= OBS_KEY_NUM9) {
		char c = static_cast<char>('0' + (combo.key - OBS_KEY_NUM0));
		result += "Num " + std::string(1, c);
	} else {
		switch (combo.key) {
		case OBS_KEY_SPACE: result += "Space"; break;
		case OBS_KEY_RETURN: result += "Return"; break;
		case OBS_KEY_ESCAPE: result += "Escape"; break;
		case OBS_KEY_TAB: result += "Tab"; break;
		case OBS_KEY_BACKSPACE: result += "Backspace"; break;
		case OBS_KEY_INSERT: result += "Insert"; break;
		case OBS_KEY_DELETE: result += "Delete"; break;
		case OBS_KEY_HOME: result += "Home"; break;
		case OBS_KEY_END: result += "End"; break;
		case OBS_KEY_PAGEUP: result += "PageUp"; break;
		case OBS_KEY_PAGEDOWN: result += "PageDown"; break;
		case OBS_KEY_UP: result += "Up"; break;
		case OBS_KEY_DOWN: result += "Down"; break;
		case OBS_KEY_LEFT: result += "Left"; break;
		case OBS_KEY_RIGHT: result += "Right"; break;
		default: result += "Key_" + std::to_string(combo.key); break;
		}
	}

	return result;
}

std::string HotkeyManager::normalize_combo_string(const std::string &str)
{
	obs_key_combination_t combo = parse_combo(str);
	return format_combo(combo);
}

} // namespace playtape::core
