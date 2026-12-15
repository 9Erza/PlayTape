#include "playtape/logic/ui_tour_fixture.hpp"

// The --ui-tour library that matches the A++ mockups; dev only, see PLAYTAPE_UI_TOUR_ART.

namespace playtape::logic {

namespace {

constexpr int64_t kMinute = 60;
constexpr int64_t kHour = 60 * kMinute;
constexpr int64_t kDay = 24 * kHour;

} // namespace

std::vector<TourSampleClip> tour_design_clips(const std::string &art_dir, bool english)
{
	const auto art = [&art_dir](const char *name) { return art_dir + "/" + name; };
	std::vector<TourSampleClip> clips{
		{"Counter-Strike 2", "cs2.exe", 42, 11 * kMinute, false, false, 0, "Clutch 1v3 na Mirage",
		 art("generated.png")},
		{"Counter-Strike 2", "cs2.exe", 120, 24 * kMinute, false, false, 0, "Counter-Strike 2 21-15-03",
		 art("generated.png")},
		{"Counter-Strike 2", "cs2.exe", 30, 37 * kMinute, false, false, 0, "Counter-Strike 2 20-38-44",
		 art("generated-7.png")},
		{"Neon Drift GP", "neondrift.exe", 68, kDay, false, false, 0, "Ostatni zakręt finału",
		 art("generated-2.png")},
		{"Ember Realm", "emberrealm.exe", 151, kDay + kHour, true, false, 0, "Smok popiołów — boss",
		 art("generated-4.png")},
		{"Rift Arena", "riftarena.exe", 48, 3 * kDay, false, true, 0, "Pentakill pod wieżą",
		 art("generated-5.png")},
		{"Starforge", "starforge.exe", 57, 3 * kDay + kHour, false, false, 0, "Lądowanie na stacji Keplar",
		 art("generated-3.png")},
		{"Voidfall Squad", "voidfall.exe", 104, 8 * kDay, false, false, 0, "Ekstrakcja pod ostrzałem",
		 art("generated-7.png")},
		{"Starforge", "starforge.exe", 96, 8 * kDay + kHour, false, false, 0, "Abordaż stacji",
		 art("generated-3.png")},
	};
	if (english) {
		const char *titles[] = {"Clutch 1v3 on Mirage", nullptr, nullptr, "Final corner finish", "Ashen Dragon boss",
					"Pentakill under the tower", "Landing at Kepler Station", "Extraction under fire",
					"Boarding the station"};
		for (size_t i = 0; i < clips.size(); ++i)
			if (titles[i]) clips[i].title = titles[i];
	}
	return clips;
}

} // namespace playtape::logic
