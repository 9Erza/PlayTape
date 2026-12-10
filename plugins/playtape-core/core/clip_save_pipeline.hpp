#pragma once

// A-02b: everything that happens after OBS reports a saved replay, without widgets:
// L-02 rename / L-02b per-game folder, game icon (hook), Smart Clip tagging, PERF-03 registration,
// UX-13 marker, UX-07a short clip (hook), UX-07b library limit, M3-E notification and disk check.
// The workspace only shows the result (banner, "Edit clip" action).

#include "core/clip_metadata.hpp"
#include "core/game_identity.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace playtape::core {

// Inputs of one save, read from the services by `read_clip_save_request` or built by a test.
struct ClipSaveRequest {
	std::string clip_path; // as OBS wrote it (UTF-8)
	uint64_t file_size_bytes = 0;
	GameIdentity identity; // current game session (empty outside a game)
	bool has_active_game = false;
	bool name_after_game = false;      // L-02
	bool game_folders = false;         // L-02b
	int library_limit_gb = 0;          // UX-07b, 0 = off
	double mark_seconds_before_end = -1.0; // UX-13, < 0 = no mark
	int short_clip_seconds = 0;        // UX-07a, 0 = keep the full clip
};

struct ClipSaveResult {
	std::string clip_path; // final path (native separators) after rename/move
	bool moved = false;    // the file was renamed or moved
	std::string clip_id;
	bool is_smart_clip = false;
	std::string smart_event_description;
	std::string file_name;  // file name of clip_path
	std::string game_label; // game name, exe name or "Wideo"
};

// Callbacks for the parts that need QtWidgets or the editor; all optional.
struct ClipSaveHooks {
	// L-08c: cache the game's exe icon (QFileIconProvider lives in QtWidgets).
	std::function<void(const GameIdentity &identity)> remember_game_icon;
	// UX-07a: cut the last `keep_seconds` out of the probed clip.
	std::function<void(const ClipMetadata &probed, int keep_seconds, const GameIdentity &identity,
			   double mark_seconds_before_end)>
		trim_short_clip;
	// UX-07b: runs on the main thread after the Recycle Bin work, only when clips were moved.
	std::function<void(int moved)> library_cleaned;
};

// L-02/L-02b: renames the clip to "<game> YYYY-MM-DD HH-mm-ss.<ext>" and/or moves it to
// "<folder>/<game>/". Returns the new path (native separators), or the original path when nothing
// was asked, the game is unknown or the rename failed (file still locked).
std::string place_saved_clip(const std::string &clip_path, const std::string &game_name, bool rename,
			     bool move_to_game_folder);

// Runs the whole pipeline for one saved clip (main thread). Returns nothing when the file is missing.
std::optional<ClipSaveResult> process_saved_clip(const ClipSaveRequest &request, const ClipSaveHooks &hooks);

// Reads the request from Config, the game session and the ReplayController (consumes the pending
// short-clip request). Empty when no saved clip is known or it is not on disk yet.
std::optional<ClipSaveRequest> read_clip_save_request();

// Production entry point: read_clip_save_request + process_saved_clip + ReplayController path update,
// tray notification and the disk space check.
std::optional<ClipSaveResult> handle_replay_buffer_saved(const ClipSaveHooks &hooks);

} // namespace playtape::core
