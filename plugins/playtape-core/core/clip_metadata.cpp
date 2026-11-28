#include "clip_metadata.hpp"
#include "core_text.hpp"
#include "playtape/logic/clip_naming.hpp"

#include <cstdio>
#include <ctime>
#include <cmath>
#include <algorithm>
#include <QJsonArray>
#include <QString>

namespace playtape::core {

std::string ClipMetadata::formatted_duration() const
{
	int total_sec = static_cast<int>(std::round(duration_seconds));
	if (total_sec < 0) total_sec = 0;

	int hours = total_sec / 3600;
	int mins = (total_sec % 3600) / 60;
	int secs = total_sec % 60;

	char buf[32];
	if (hours > 0) {
		std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hours, mins, secs);
	} else {
		std::snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
	}
	return std::string(buf);
}

std::string ClipMetadata::formatted_date() const
{
	if (created_at <= 0) return "--";

	std::time_t t = static_cast<std::time_t>(created_at);
	std::tm tm_buf;
#if defined(_WIN32)
	localtime_s(&tm_buf, &t);
#else
	localtime_r(&t, &tm_buf);
#endif
	char buf[64];
	std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm_buf);
	return std::string(buf);
}

std::string ClipMetadata::formatted_size() const
{
	double bytes = static_cast<double>(file_size_bytes);
	char buf[32];
	if (bytes >= 1024.0 * 1024.0 * 1024.0) {
		double gb = bytes / (1024.0 * 1024.0 * 1024.0);
		std::snprintf(buf, sizeof(buf), "%.2f GB", gb);
	} else {
		double mb = bytes / (1024.0 * 1024.0);
		std::snprintf(buf, sizeof(buf), "%.1f MB", mb);
	}
	return std::string(buf);
}

std::string ClipMetadata::resolution_fps_string() const
{
	if (width <= 0 || height <= 0) {
		return {};
	}
	std::string res;
	bool short_form = true;
	if (height == 1080 || height == 1440 || height == 720) {
		res = std::to_string(height) + "p";
	} else if (height == 2160) {
		res = "4K";
	} else {
		res = std::to_string(width) + "x" + std::to_string(height);
		short_form = false;
	}
	if (fps > 0) {
		res += short_form ? std::to_string(fps) : " @ " + std::to_string(fps) + "fps";
	}
	return res;
}

std::string ClipMetadata::codec_badge() const
{
	std::string c = video_codec;
	std::transform(c.begin(), c.end(), c.begin(), ::tolower);
	if (c.find("av1") != std::string::npos) return "AV1";
	if (c.find("264") != std::string::npos || c.find("avc") != std::string::npos) return "H.264";
	if (c.find("265") != std::string::npos || c.find("hevc") != std::string::npos) return "HEVC";
	return video_codec; // empty when unknown
}

std::string ClipMetadata::quality_badge() const
{
	const std::string res = resolution_fps_string();
	const std::string codec = codec_badge();
	if (!res.empty() && !codec.empty()) {
		return res + " • " + codec;
	}
	return res.empty() ? codec : res;
}

std::string ClipMetadata::audio_tracks_badge() const
{
	if (audio_track_count <= 0) {
		return {};
	}
	if (audio_track_count == 1) {
		return "Stereo";
	}
	return core_text_arg("PlayTape.Clips.AudioTracks", "%1 ścieżki", std::to_string(audio_track_count));
}

std::string ClipMetadata::smart_clip_badge() const
{
	if (!is_smart_clip) return "";
	if (!smart_event_type.empty()) {
		return "⚡ " + smart_event_type;
	}
	return "⚡ Smart Clip";
}

QJsonObject ClipMetadata::to_json() const
{
	QJsonObject obj;
	obj["id"] = QString::fromStdString(id);
	obj["file_path"] = QString::fromStdString(file_path);
	obj["file_name"] = QString::fromStdString(file_name);
	obj["display_title"] = QString::fromStdString(display_title);
	obj["game_id"] = QString::fromStdString(game_id);
	obj["game_name"] = QString::fromStdString(game_name);
	obj["created_at"] = static_cast<qint64>(created_at);
	obj["file_size_bytes"] = static_cast<qint64>(file_size_bytes);
	obj["duration_seconds"] = duration_seconds;
	obj["width"] = width;
	obj["height"] = height;
	obj["fps"] = fps;
	obj["video_codec"] = QString::fromStdString(video_codec);
	obj["audio_track_count"] = audio_track_count;
	QJsonArray tracks_arr;
	for (const auto &t : audio_track_names) {
		tracks_arr.append(QString::fromStdString(t));
	}
	obj["audio_track_names"] = tracks_arr;
	obj["is_favorite"] = is_favorite;
	obj["is_exported"] = is_exported;
	obj["source_clip_id"] = QString::fromStdString(source_clip_id);
	obj["thumbnail_path"] = QString::fromStdString(thumbnail_path);
	obj["is_missing"] = is_missing;

	// Smart Clips M4-B
	obj["is_smart_clip"] = is_smart_clip;
	obj["smart_event_type"] = QString::fromStdString(smart_event_type);
	obj["smart_event_description"] = QString::fromStdString(smart_event_description);
	obj["smart_provider"] = QString::fromStdString(smart_provider);
	obj["smart_rule_id"] = QString::fromStdString(smart_rule_id);
	obj["smart_event_timestamp"] = static_cast<qint64>(smart_event_timestamp);
	obj["highlight_marker_sec"] = highlight_marker_sec;
	obj["is_trimmed"] = is_trimmed;

	return obj;
}

ClipMetadata ClipMetadata::from_json(const QJsonObject &obj)
{
	ClipMetadata clip;
	clip.id = obj["id"].toString().toStdString();
	clip.file_path = obj["file_path"].toString().toStdString();
	clip.file_name = obj["file_name"].toString().toStdString();
	clip.display_title = obj["display_title"].toString().toStdString();
	clip.game_id = obj["game_id"].toString("other").toStdString();
	clip.game_name = logic::normalize_stored_game_name(obj["game_name"].toString().toStdString());
	clip.created_at = static_cast<int64_t>(obj["created_at"].toInteger());
	clip.file_size_bytes = static_cast<uint64_t>(obj["file_size_bytes"].toInteger());
	clip.duration_seconds = obj["duration_seconds"].toDouble();
	clip.width = obj["width"].toInt(0);
	clip.height = obj["height"].toInt(0);
	clip.fps = obj["fps"].toInt(0);
	clip.video_codec = obj["video_codec"].toString().toStdString();
	clip.audio_track_count = obj["audio_track_count"].toInt(0);
	if (obj.contains("audio_track_names")) {
		QJsonArray arr = obj["audio_track_names"].toArray();
		for (const auto &val : arr) {
			clip.audio_track_names.push_back(val.toString().toStdString());
		}
	}
	clip.is_favorite = obj["is_favorite"].toBool(false);
	clip.is_exported = obj["is_exported"].toBool(false);
	clip.source_clip_id = obj["source_clip_id"].toString().toStdString();
	clip.thumbnail_path = obj["thumbnail_path"].toString().toStdString();
	clip.is_missing = obj["is_missing"].toBool(false);

	// Smart Clips M4-B
	clip.is_smart_clip = obj["is_smart_clip"].toBool(false);
	clip.smart_event_type = obj["smart_event_type"].toString().toStdString();
	clip.smart_event_description = obj["smart_event_description"].toString().toStdString();
	clip.smart_provider = obj["smart_provider"].toString().toStdString();
	clip.smart_rule_id = obj["smart_rule_id"].toString().toStdString();
	clip.smart_event_timestamp = static_cast<int64_t>(obj["smart_event_timestamp"].toInteger(0));
	clip.highlight_marker_sec = obj["highlight_marker_sec"].toDouble(-1.0);
	clip.is_trimmed = obj["is_trimmed"].toBool(false);

	return clip;
}

} // namespace playtape::core
