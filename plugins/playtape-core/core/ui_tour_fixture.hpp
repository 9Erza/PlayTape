#pragma once

// UI-02: sample data for `PlayTape.exe --portable --ui-tour <dir>`. The tour gets its own folder in
// %TEMP% (PlayTape-ui-tour-<pid>) with the clip index, thumbnails and 10 short ffmpeg test clips, so
// the library, editor and home page are screenshotted with content. The real recordings folder
// (%USERPROFILE%\Videos\PlayTape) and the portable clip index are never read or written by the tour.
// The folder is removed when the services shut down; stale folders of crashed tours on the next tour.

#include "playtape/logic/ui_tour_fixture.hpp"

#include <QString>

#include <cstdint>
#include <vector>

namespace playtape::core {

class UiTourFixture {
public:
	static constexpr const char *kFolderPrefix = "PlayTape-ui-tour-"; // PT_NO_LOC
	static constexpr const char *kMarkerFile = ".playtape-ui-tour";   // PT_NO_LOC

	// <temp>/PlayTape-ui-tour-<pid> (not created).
	static QString folder_for_this_process();
	// Creates `root` with its marker file and makes it the active fixture. Removes stale fixture
	// folders of earlier tours first. Returns false when the folder cannot be created.
	static bool activate(const QString &root);
	// The active fixture root, or empty outside the tour.
	static QString active_root();
	// Where the sample clips are (the library scans this instead of the OBS recording folder).
	static QString clips_folder(const QString &root);
	static QString active_clips_folder();

	// Only a direct child of the temp folder, named PlayTape-ui-tour-*, with the marker file inside.
	static bool is_fixture_folder(const QString &dir);
	// Recursively removes a fixture folder; refuses anything is_fixture_folder() rejects.
	static bool remove_folder(const QString &dir);
	// Removes the active fixture folder (service shutdown) and forgets it.
	static void deactivate_and_remove();
	// Fixture folders of other runs older than `min_age_sec` (a crashed tour never removed its own).
	static int remove_stale_folders(int64_t min_age_sec = 3600);

	// Encodes the samples into clips_folder(root) with ffmpeg (blocking, about a second per clip) and,
	// when `register_in_index`, adds them to ClipIndexManager with their game, age, favorite and
	// Smart Clip flags. Returns how many clips were created.
	static int create_sample_clips(const QString &root, const QString &ffmpeg,
				       const std::vector<logic::TourSampleClip> &samples, int64_t now_sec,
				       bool register_in_index);
};

} // namespace playtape::core
