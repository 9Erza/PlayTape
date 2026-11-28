#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <QJsonObject>

namespace playtape::core {

struct ClipMetadata {
	std::string id;                             // Persistent unique identifier
	std::string file_path;                      // Absolute path to physical file
	std::string file_name;                      // Base file name (e.g. "Replay 2026-11-12.mp4")
	std::string display_title;                  // Custom user-editable display title
	std::string game_id;                        // Associated game ID (e.g. "steam:730" or "other")
	std::string game_name;                      // Display game name; empty = "Other recordings" (L-02b)
	int64_t created_at = 0;                     // Creation timestamp (unix epoch seconds)
	uint64_t file_size_bytes = 0;               // File size in bytes
	double duration_seconds = 0.0;              // Duration in seconds
	// L-07: 0 / empty = unknown (ffprobe missing or failed). Never invent 1080p60 AV1.
	int width = 0;                              // Video width
	int height = 0;                             // Video height
	int fps = 0;                                // Video frame rate
	std::string video_codec;                    // Video codec ("av1", "h264", "hevc")
	int audio_track_count = 0;                  // Number of recorded audio tracks
	std::vector<std::string> audio_track_names; // Names/roles of tracks
	bool is_favorite = false;                   // User marked as favorite
	bool is_exported = false;                   // Clip created by ClipEditor export
	std::string source_clip_id;                 // Parent clip ID if exported
	std::string thumbnail_path;                 // Path to cached thumbnail on disk
	bool is_missing = false;                    // File missing/unreachable on disk

	// Smart Clips Metadata (M4-B)
	bool is_smart_clip = false;                 // Automatically recorded by Smart Clips
	std::string smart_event_type;               // e.g. "Kill", "MultiKill", "RoundEnd", "Objective"
	std::string smart_event_description;        // e.g. "CS2 — seria 3 zabójstw", "LoL — Baron Steal"
	std::string smart_provider;                 // "cs2_gsi", "lol_live_client"
	std::string smart_rule_id;                  // Triggered rule ID
	int64_t smart_event_timestamp = 0;          // Epoch milliseconds of event
	double highlight_marker_sec = -1.0;         // Offset in seconds within the clip where highlight occurred
	bool is_trimmed = false;                    // Whether sub-clip was trimmed

	std::string formatted_duration() const;
	std::string formatted_date() const;
	std::string formatted_size() const;
	std::string resolution_fps_string() const;
	std::string codec_badge() const;
	std::string audio_tracks_badge() const;
	std::string smart_clip_badge() const;
	// "1440p60 • AV1"; only the parts that are known, empty when nothing is known.
	std::string quality_badge() const;

	QJsonObject to_json() const;
	static ClipMetadata from_json(const QJsonObject &obj);
};

} // namespace playtape::core
