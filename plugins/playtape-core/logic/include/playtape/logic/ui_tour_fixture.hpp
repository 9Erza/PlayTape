#pragma once

// UI-02: sample data for `--ui-tour` (library, editor and home page with content instead of empty
// states) and the scratch\ui-tour\index.html gallery. Pure data and string building; the files are
// generated and registered by core/ui_tour_fixture.cpp. Dev-only content: nothing here is shown to
// users outside the tour.

#include <cstdint>
#include <string>
#include <vector>

namespace playtape::logic {

struct TourSampleClip {
	std::string game_name; // empty = "Other recordings"
	std::string game_exe;
	int duration_sec = 0;
	int64_t age_sec = 0;   // created_at = now - age_sec
	bool favorite = false;
	bool smart = false;
	int hue = 0;           // ffmpeg hue shift, so the thumbnails differ per game
	std::string title{};   // display title; empty = the file name
	std::string art{};     // still image for the picture; empty = the test pattern
};

// 10 clips, 2 named games + other recordings, one favorite, one Smart Clip, spread over today,
// yesterday, this week and older.
std::vector<TourSampleClip> tour_sample_clips();

// The library of the A++ mockups (same titles and pictures), for reference-to-render comparisons.
// `art_dir` holds generated*.png; used only when PLAYTAPE_UI_TOUR_ART points at it.
// `english` swaps the Polish titles for English ones, so an EN render shows no Polish sample text.
std::vector<TourSampleClip> tour_design_clips(const std::string &art_dir, bool english = false);

// ffmpeg arguments (without the executable) for a 30 fps H.264 + AAC test clip.
std::vector<std::string> tour_sample_ffmpeg_args(const TourSampleClip &clip, const std::string &out_path);

// "Counter-Strike 2 2026-12-10 21-14-03" style base name (no extension) from local time parts.
std::string tour_sample_file_stem(const TourSampleClip &clip, int year, int month, int day, int hour, int minute,
				  int second);

// Gallery of the tour PNGs: "<W>x<H>_<NN>_<step>.png" files are grouped by step with the sizes side by
// side (smallest first); every other PNG is listed after them, sorted by name. Names are HTML-escaped.
std::string tour_gallery_html(const std::vector<std::string> &png_names);

std::string html_escape(const std::string &text);

} // namespace playtape::logic
