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
	std::string game_name = "Inne nagrania";    // Display game name
	int64_t created_at = 0;                     // Creation timestamp (unix epoch seconds)
	uint64_t file_size_bytes = 0;               // File size in bytes
	double duration_seconds = 0.0;              // Duration in seconds
	int width = 1920;                           // Video width
	int height = 1080;                          // Video height
	int fps = 60;                               // Video frame rate
	std::string video_codec = "av1";            // Video codec ("av1", "h264", "hevc")
	int audio_track_count = 1;                  // Number of recorded audio tracks
	std::vector<std::string> audio_track_names; // Names/roles of tracks
	bool is_favorite = false;                   // User marked as favorite
	bool is_exported = false;                   // Clip created by ClipEditor export
	std::string source_clip_id;                 // Parent clip ID if exported
	std::string thumbnail_path;                 // Path to cached thumbnail on disk
	bool is_missing = false;                    // File missing/unreachable on disk

	std::string formatted_duration() const;
	std::string formatted_date() const;
	std::string formatted_size() const;
	std::string resolution_fps_string() const;
	std::string codec_badge() const;
	std::string audio_tracks_badge() const;

	QJsonObject to_json() const;
	static ClipMetadata from_json(const QJsonObject &obj);
};

} // namespace playtape::core
