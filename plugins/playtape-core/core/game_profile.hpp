#pragma once

#include <string>
#include <cstdint>

#include "playtape/logic/aspect_fit.hpp"

namespace playtape::core {

enum class CaptureMethod {
	WindowCapture = 0,  // OBS window_capture (Windows Graphics Capture); the default
	DisplayCapture = 1  // OBS monitor_capture: records the whole screen, only on the user's explicit choice
};

inline const char *capture_method_to_string(CaptureMethod method)
{
	return method == CaptureMethod::DisplayCapture ? "display_capture" : "window_capture";
}

inline CaptureMethod capture_method_from_string(const std::string &str)
{
	if (str == "display_capture" || str == "monitor_capture" || str == "display") {
		return CaptureMethod::DisplayCapture;
	}
	// Everything else, including the removed "game_capture", is a window: never widen to the screen.
	return CaptureMethod::WindowCapture;
}

// T-02b: the fit math and enum live in playtape-logic.
using logic::AspectRatioMode;

inline const char *aspect_ratio_mode_to_string(AspectRatioMode mode)
{
	switch (mode) {
	case AspectRatioMode::Fit:
		return "fit";
	case AspectRatioMode::Fill:
		return "fill";
	case AspectRatioMode::Stretch:
		return "stretch";
	case AspectRatioMode::Manual:
		return "manual";
	default:
		return "fit";
	}
}

inline AspectRatioMode aspect_ratio_mode_from_string(const std::string &str)
{
	if (str == "fill") {
		return AspectRatioMode::Fill;
	}
	if (str == "stretch") {
		return AspectRatioMode::Stretch;
	}
	if (str == "manual") {
		return AspectRatioMode::Manual;
	}
	return AspectRatioMode::Fit;
}

struct GameProfile {
	std::string profile_id;       // e.g. "default", "steam:730", "epic:Fortnite", "exe:game.exe:a1b2c3d4"
	std::string game_name;        // Display name: "Counter-Strike 2"
	std::string exe_name;         // Executable name: "cs2.exe"
	std::string install_dir;      // Normalized path or folder e.g. "c:/games/cs2"
	std::string scene_name;       // Assigned OBS scene name: "PlayTape - Counter-Strike 2"
	uint32_t replay_seconds = 60; // 0 = inherit global config
	CaptureMethod capture_method = CaptureMethod::WindowCapture;
	CaptureMethod active_capture_method = CaptureMethod::WindowCapture;
	AspectRatioMode aspect_ratio_mode = AspectRatioMode::Fit;
	int crop_left = 0;
	int crop_top = 0;
	int crop_right = 0;
	int crop_bottom = 0;
	bool auto_fit_mode = true;    // Auto-fit on frame dimension arrival
	bool manual_override = false; // True if user explicitly selected capture method or aspect ratio
	bool is_pinned = false;       // If pinned, automation will not auto-switch away from this profile
	std::string notes;

	// Audio settings per profile (M2-D)
	float game_audio_volume = 1.0f;       // 1.0 = 100% / 0 dB
	bool game_audio_muted = false;
	bool mic_enabled_override = false;    // Whether this profile overrides global mic state
	bool mic_enabled = false;             // Per-profile mic enabled
	float mic_volume_override = -1.0f;    // < 0 means inherit global, otherwise 0.0 - 2.0
	bool system_audio_enabled = false;    // System desktop audio disabled by default

	int64_t created_at = 0;       // Epoch timestamp seconds
	int64_t updated_at = 0;       // Epoch timestamp seconds
};

} // namespace playtape::core
