#include "playtape/logic/ui_tour_fixture.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

namespace playtape::logic {

namespace {

constexpr int64_t kMinute = 60;
constexpr int64_t kHour = 60 * kMinute;
constexpr int64_t kDay = 24 * kHour;

// "1280x720_05_settings-recording.png" -> size "1280x720" (width 1280), key "05_settings-recording".
bool split_step_name(const std::string &name, std::string &size, int &width, std::string &key)
{
	const std::string ext = ".png";
	if (name.size() <= ext.size() || name.compare(name.size() - ext.size(), ext.size(), ext) != 0) {
		return false;
	}
	const auto x = name.find('x');
	const auto underscore = name.find('_');
	if (x == std::string::npos || underscore == std::string::npos || x == 0 || x > 5 || x > underscore) {
		return false;
	}
	for (size_t i = 0; i < underscore; ++i) {
		if (i != x && (name[i] < '0' || name[i] > '9')) {
			return false;
		}
	}
	if (x + 1 == underscore) {
		return false;
	}
	size = name.substr(0, underscore);
	width = std::stoi(name.substr(0, x));
	key = name.substr(underscore + 1, name.size() - ext.size() - underscore - 1);
	return !key.empty();
}

} // namespace

std::vector<TourSampleClip> tour_sample_clips()
{
	// Kept short: 10 clips encode in a few seconds with ultrafast x264.
	return {
		{"Counter-Strike 2", "cs2.exe", 45, 12 * kMinute, true, false, 0},
		{"Counter-Strike 2", "cs2.exe", 30, 40 * kMinute, false, true, 0},
		{"Rocket League", "RocketLeague.exe", 60, 2 * kHour, false, false, 140},
		{"Counter-Strike 2", "cs2.exe", 20, kDay + 3 * kHour, false, false, 0},
		{"Rocket League", "RocketLeague.exe", 90, kDay + 5 * kHour, false, false, 140},
		{"", "", 15, kDay + 8 * kHour, false, false, 260},
		{"Counter-Strike 2", "cs2.exe", 75, 3 * kDay, false, false, 0},
		{"Rocket League", "RocketLeague.exe", 12, 4 * kDay + 2 * kHour, false, false, 140},
		{"Counter-Strike 2", "cs2.exe", 40, 12 * kDay, false, false, 0},
		{"", "", 25, 20 * kDay, false, false, 260},
	};
}

std::vector<std::string> tour_sample_ffmpeg_args(const TourSampleClip &clip, const std::string &out_path)
{
	const std::string duration = std::to_string(std::max(1, clip.duration_sec));
	std::vector<std::string> args = {"-hide_banner", "-loglevel", "error", "-y"};
	const bool still = !clip.art.empty();
	if (still) {
		args.insert(args.end(), {"-loop", "1", "-framerate", "30", "-t", duration, "-i", clip.art});
	} else {
		args.insert(args.end(), {"-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=" + duration});
	}
	// Silence: tour renders must never beep.
	args.insert(args.end(), {"-f", "lavfi", "-i", "anullsrc=channel_layout=stereo:sample_rate=48000"});
	const std::string filter = still ? std::string("scale=1920:1080:force_original_aspect_ratio=increase,crop=1920:1080")
					 : "hue=h=" + std::to_string(clip.hue);
	args.insert(args.end(), {"-vf", filter, "-c:v", "libx264", "-preset", "ultrafast", "-crf", still ? "26" : "35",
				 "-pix_fmt", "yuv420p", "-threads", "2", "-c:a", "aac", "-b:a", "64k", "-shortest", out_path});
	return args;
}

std::string tour_sample_file_stem(const TourSampleClip &clip, int year, int month, int day, int hour, int minute,
				  int second)
{
	char stamp[32];
	std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d %02d-%02d-%02d", year, month, day, hour, minute, second);
	return (clip.game_name.empty() ? std::string("Replay") : clip.game_name) + " " + stamp; // PT_NO_LOC
}

std::string html_escape(const std::string &text)
{
	std::string out;
	out.reserve(text.size());
	for (const char c : text) {
		switch (c) {
		case '&': out += "&amp;"; break;
		case '<': out += "&lt;"; break;
		case '>': out += "&gt;"; break;
		case '"': out += "&quot;"; break;
		case '\'': out += "&#39;"; break;
		default: out += c; break;
		}
	}
	return out;
}

std::string tour_gallery_html(const std::vector<std::string> &png_names)
{
	std::map<int, std::string> sizes;                          // width -> "WxH"
	std::map<std::string, std::map<std::string, std::string>> steps; // key -> size -> file
	std::set<std::string> others;
	for (const auto &name : png_names) {
		std::string size, key;
		int width = 0;
		if (split_step_name(name, size, width, key)) {
			sizes[width] = size;
			steps[key][size] = name;
		} else if (name.size() > 4 && name.compare(name.size() - 4, 4, ".png") == 0) {
			others.insert(name);
		}
	}

	std::string html =
		"<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><title>PlayTape UI tour</title>\n"
		"<style>body{background:#0D1017;color:#E6E8EE;font:14px 'Segoe UI',sans-serif;margin:24px}"
		"h1{font-size:22px}h2{font-size:15px;margin:28px 0 8px}.row{display:flex;gap:16px;align-items:flex-start}"
		".row figure{margin:0;flex:1;min-width:0}img{width:100%;border:1px solid #2A3142;border-radius:6px}"
		"figcaption{color:#8A93A6;font-size:12px;margin-top:4px}.grid{display:grid;"
		"grid-template-columns:repeat(auto-fill,minmax(320px,1fr));gap:16px}"
		".grid img{width:auto;max-width:100%}a{color:#8178FF}</style></head><body>\n"
		"<h1>PlayTape UI tour</h1>\n"; // PT_DEV_ONLY
	html += "<p>" + std::to_string(steps.size()) + " steps, " + std::to_string(others.size()) +
		" dialogs and widgets</p>\n"; // PT_DEV_ONLY
	for (const auto &[key, files] : steps) {
		html += "<h2>" + html_escape(key) + "</h2>\n<div class=\"row\">\n";
		for (const auto &[width, size] : sizes) {
			const auto it = files.find(size);
			if (it == files.end()) {
				continue;
			}
			const std::string file = html_escape(it->second);
			html += "<figure><a href=\"" + file + "\"><img loading=\"lazy\" src=\"" + file + "\" alt=\"" + file +
				"\"></a><figcaption>" + html_escape(size) + "</figcaption></figure>\n";
		}
		html += "</div>\n";
	}
	if (!others.empty()) {
		html += "<h2>Dialogs and widgets</h2>\n<div class=\"grid\">\n"; // PT_DEV_ONLY
		for (const auto &name : others) {
			const std::string file = html_escape(name);
			html += "<figure><a href=\"" + file + "\"><img loading=\"lazy\" src=\"" + file + "\" alt=\"" + file +
				"\"></a><figcaption>" + file + "</figcaption></figure>\n";
		}
		html += "</div>\n";
	}
	html += "</body></html>\n";
	return html;
}

} // namespace playtape::logic
