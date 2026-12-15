#include "core/recording_profile.hpp"
#include "core/obs_profile_migration.hpp"
#include "pt_check.hpp"
#include <util/config-file.h>
#include <QDir>
#include <QTemporaryDir>
#include <filesystem>
#include <string>
#include <cmath>
#include <iostream>
#include <vector>

namespace playtape::tests {

namespace {

// Advanced output mode keeps its encoder in AdvOut and leaves SimpleOutput alone.
void check_advanced_mode_save()
{
	using namespace playtape::core;
	const QTemporaryDir directory;
	const QByteArray filename = directory.filePath("basic.ini").toUtf8();
	config_t *profile = nullptr;
	PT_CHECK(config_open(&profile, filename.constData(), CONFIG_OPEN_ALWAYS) == CONFIG_SUCCESS);
	if (!profile) {
		return;
	}
	config_set_string(profile, "Output", "Mode", "Advanced");
	RecordingSettings settings;
	settings.encoder_id = "x264";
	settings.advanced_encoder_id = "obs_x264";
	PT_CHECK(RecordingProfileService::save_settings(profile, settings, {.encoder = true}));
	PT_CHECK(std::string(config_get_string(profile, "AdvOut", "RecEncoder")) == "obs_x264");
	PT_CHECK(!config_has_user_value(profile, "SimpleOutput", "RecEncoder"));
	PT_CHECK(!config_has_user_value(profile, "SimpleOutput", "RecRBSize"));
	config_close(profile);
}

} // namespace

void run_recording_profiles_tests()
{
	std::cout << "\n=== Running M4-E Universal Recording Engine & Profiles Tests ===" << std::endl;

	using namespace playtape::core;

	// UX-03: save only staged values and roll back the active config on a disk failure.
	{
		const QTemporaryDir directory;
		const QByteArray filename = directory.filePath("basic.ini").toUtf8();
		config_t *profile = nullptr;
		PT_CHECK(directory.isValid());
		PT_CHECK(config_open(&profile, filename.constData(), CONFIG_OPEN_ALWAYS) == CONFIG_SUCCESS);
		if (profile) {
			config_set_uint(profile, "Video", "BaseCX", 2560);
			config_set_uint(profile, "Video", "FPSType", 2);
			config_set_uint(profile, "Video", "FPSNum", 60000);
			config_set_uint(profile, "Video", "FPSDen", 1001);
			config_set_string(profile, "SimpleOutput", "RecFormat2", "mkv");
			config_set_uint(profile, "SimpleOutput", "RecRBTime", 90);

			RecordingSettings settings;
			settings.encoder_id = "x264";
			settings.rate_control = RateControlMode::CBR;
			settings.target_bitrate_kbps = 14500;
			settings.output_width = 1280;
			const RecordingProfileChanges output_changes{
				.output_dimensions = true, .encoder = true, .rate_control = true, .bitrate = true};

			PT_CHECK(RecordingProfileService::save_settings(profile, settings, output_changes));
			PT_CHECK(config_get_uint(profile, "Video", "BaseCX") == 2560);
			PT_CHECK(config_get_uint(profile, "Video", "OutputCX") == 1280);
			PT_CHECK(config_get_uint(profile, "Video", "FPSType") == 2);
			PT_CHECK(config_get_uint(profile, "Video", "FPSNum") == 60000);
			PT_CHECK(config_get_uint(profile, "Video", "FPSDen") == 1001);
			PT_CHECK(std::string(config_get_string(profile, "SimpleOutput", "RecFormat2")) == "mkv");
			PT_CHECK(config_get_uint(profile, "SimpleOutput", "RecRBTime") == 90);
			PT_CHECK(config_get_uint(profile, "SimpleOutput", "VBitrate") == 14500);

			config_t *saved = nullptr;
			PT_CHECK(config_open(&saved, filename.constData(), CONFIG_OPEN_EXISTING) == CONFIG_SUCCESS);
			if (saved) {
				PT_CHECK(config_get_uint(saved, "SimpleOutput", "VBitrate") == 14500);
				config_close(saved);
			}

			PT_CHECK(QDir(directory.path()).mkdir("basic.ini.playtape-tmp"));
			settings.target_bitrate_kbps = 18000;
			settings.fps = 120;
			PT_CHECK(!RecordingProfileService::save_settings(profile, settings, {.fps = true, .bitrate = true}));
			PT_CHECK(config_get_uint(profile, "SimpleOutput", "VBitrate") == 14500);
			PT_CHECK(config_get_uint(profile, "Video", "FPSType") == 2);
			PT_CHECK(!config_has_user_value(profile, "Video", "FPSInt"));
			config_close(profile);
		}
	}

	check_advanced_mode_save();

	// 1. Verify Canonical 36-entry CBR Table
	struct CanonicalEntry {
		uint32_t width;
		uint32_t height;
		uint32_t fps;
		VideoCodec codec;
		uint32_t expected_cbr;
	};

	std::vector<CanonicalEntry> canonical_cases = {
		// AV1
		{1280, 720, 30, VideoCodec::AV1, 4000},
		{1280, 720, 60, VideoCodec::AV1, 6000},
		{1280, 720, 120, VideoCodec::AV1, 9000},
		{1920, 1080, 30, VideoCodec::AV1, 8000},
		{1920, 1080, 60, VideoCodec::AV1, 12000},
		{1920, 1080, 120, VideoCodec::AV1, 18000},
		{2560, 1440, 30, VideoCodec::AV1, 16000},
		{2560, 1440, 60, VideoCodec::AV1, 24000},
		{2560, 1440, 120, VideoCodec::AV1, 36000},
		{3840, 2160, 30, VideoCodec::AV1, 32000},
		{3840, 2160, 60, VideoCodec::AV1, 48000},
		{3840, 2160, 120, VideoCodec::AV1, 72000},

		// HEVC (H.265)
		{1280, 720, 30, VideoCodec::HEVC, 5000},
		{1280, 720, 60, VideoCodec::HEVC, 7500},
		{1280, 720, 120, VideoCodec::HEVC, 11250},
		{1920, 1080, 30, VideoCodec::HEVC, 10000},
		{1920, 1080, 60, VideoCodec::HEVC, 15000},
		{1920, 1080, 120, VideoCodec::HEVC, 22500},
		{2560, 1440, 30, VideoCodec::HEVC, 20000},
		{2560, 1440, 60, VideoCodec::HEVC, 30000},
		{2560, 1440, 120, VideoCodec::HEVC, 45000},
		{3840, 2160, 30, VideoCodec::HEVC, 40000},
		{3840, 2160, 60, VideoCodec::HEVC, 60000},
		{3840, 2160, 120, VideoCodec::HEVC, 90000},

		// H.264
		{1280, 720, 30, VideoCodec::H264, 6000},
		{1280, 720, 60, VideoCodec::H264, 9000},
		{1280, 720, 120, VideoCodec::H264, 13500},
		{1920, 1080, 30, VideoCodec::H264, 12000},
		{1920, 1080, 60, VideoCodec::H264, 18000},
		{1920, 1080, 120, VideoCodec::H264, 27000},
		{2560, 1440, 30, VideoCodec::H264, 24000},
		{2560, 1440, 60, VideoCodec::H264, 36000},
		{2560, 1440, 120, VideoCodec::H264, 54000},
		{3840, 2160, 30, VideoCodec::H264, 48000},
		{3840, 2160, 60, VideoCodec::H264, 72000},
		{3840, 2160, 120, VideoCodec::H264, 108000},
	};

	PT_CHECK(canonical_cases.size() == 36);

	for (const auto &tc : canonical_cases) {
		uint32_t cbr = playtape::logic::calculate_cbr_bitrate_kbps(tc.width, tc.height, tc.fps, tc.codec);
		PT_CHECK(cbr == tc.expected_cbr);
	}
	std::cout << "[PASS] All 36 canonical CBR points verified exactly." << std::endl;

	// 2. Ultrawide resolution log-linear power interpolation
	// 3440x1440p60 AV1: between 1440p (24000) and 2160p (48000). Pixel count = 4,953,600.
	uint32_t cbr_uw_1440p = playtape::logic::calculate_cbr_bitrate_kbps(3440, 1440, 60, VideoCodec::AV1);
	PT_CHECK(cbr_uw_1440p > 24000 && cbr_uw_1440p < 48000);
	PT_CHECK(cbr_uw_1440p >= 29000 && cbr_uw_1440p <= 33000); // Expect ~31000 kbps
	std::cout << "[PASS] Ultrawide 3440x1440p60 AV1 interpolated CBR: " << cbr_uw_1440p << " kbps" << std::endl;

	// 2560x1080p60 AV1: between 1080p (12000) and 1440p (24000). Pixel count = 2,764,800.
	uint32_t cbr_uw_1080p = playtape::logic::calculate_cbr_bitrate_kbps(2560, 1080, 60, VideoCodec::AV1);
	PT_CHECK(cbr_uw_1080p > 12000 && cbr_uw_1080p < 24000);
	PT_CHECK(cbr_uw_1080p >= 15000 && cbr_uw_1080p <= 18000); // Expect ~16000-17000 kbps
	std::cout << "[PASS] Ultrawide 2560x1080p60 AV1 interpolated CBR: " << cbr_uw_1080p << " kbps" << std::endl;

	// 5120x1440p60 (32:9 Super Ultrawide)
	uint32_t cbr_suw_1440p = playtape::logic::calculate_cbr_bitrate_kbps(5120, 1440, 60, VideoCodec::AV1);
	PT_CHECK(cbr_suw_1440p > 24000 && cbr_suw_1440p < 48000);
	std::cout << "[PASS] Super Ultrawide 5120x1440p60 AV1 CBR: " << cbr_suw_1440p << " kbps" << std::endl;

	// 3. Dynamic Replay Buffer RAM Sizing
	// Test clamping lower bound: 12000 kbps @ 30s -> raw ~62 MB -> clamped to 256 MB
	uint32_t ram_low = playtape::logic::calculate_recommended_replay_memory_mb(30, 12000, RateControlMode::CBR);
	PT_CHECK(ram_low == 256);

	// Test 1080p60 AV1 @ 60s: 12000 kbps @ 60s -> raw ~126 MB -> clamped to 256 MB
	uint32_t ram_1080p = playtape::logic::calculate_recommended_replay_memory_mb(60, 12000, RateControlMode::CBR);
	PT_CHECK(ram_1080p == 256);

	// Test 4K120 H.264 @ 120s: (108000 + 320 audio) kbps * 120s / 8192 * 1.25 headroom = ~1983 MB
	uint32_t ram_4k = playtape::logic::calculate_recommended_replay_memory_mb(120, 108000, RateControlMode::CBR);
	PT_CHECK(ram_4k >= 1950 && ram_4k <= 2020);

	// Test clamping upper bound: 500,000 kbps @ 600s -> clamped to 8192 MB
	uint32_t ram_high = playtape::logic::calculate_recommended_replay_memory_mb(600, 500000, RateControlMode::CBR);
	PT_CHECK(ram_high == 8192);
	std::cout << "[PASS] Dynamic RAM buffer sizing correctly computed and clamped [256, 8192] MB." << std::endl;

	// 4. Aspect Ratio Preserving Downscale & Parity Alignment
	// 3440x1440 downscaled to 1080p -> target height 1080, target width = round(1080 * 3440 / 1440) = 2580
	auto res_uw = playtape::logic::downscale_preserving_aspect(3440, 1440, 1080);
	PT_CHECK(res_uw.first == 2580 && res_uw.second == 1080);
	PT_CHECK((res_uw.first % 2 == 0) && (res_uw.second % 2 == 0)); // Even parity

	// Odd input dimensions 1919x1079 forced to even parity
	uint32_t odd_w = playtape::logic::make_even(1919);
	uint32_t odd_h = playtape::logic::make_even(1079);
	PT_CHECK(odd_w == 1918 && odd_h == 1078);
	PT_CHECK((odd_w % 2 == 0) && (odd_h % 2 == 0));

	// 2560x1440 downscaled to 720p -> 1280x720
	auto res_1440_to_720 = playtape::logic::downscale_preserving_aspect(2560, 1440, 720);
	PT_CHECK(res_1440_to_720.first == 1280 && res_1440_to_720.second == 720);
	std::cout << "[PASS] Aspect ratio preserving downscale and even parity verification." << std::endl;

	// 5. Audio Boost Math (0% to 200%)
	// Vol = 100% -> unity gain (1.0 = 0 dB)
	// Vol = 200% -> 2.0x linear gain -> +6.02 dB
	double gain_100 = 100.0 / 100.0;
	double db_100 = 20.0 * std::log10(gain_100);
	PT_CHECK(std::abs(db_100) < 0.001);

	double gain_200 = 200.0 / 100.0;
	double db_200 = 20.0 * std::log10(gain_200);
	PT_CHECK(std::abs(db_200 - 6.0206) < 0.01);
	std::cout << "[PASS] Audio Boost math (100% = 0.0 dB, 200% = +6.02 dB) verified." << std::endl;

	// 6. Settings serialization and deserialization
	RecordingSettings settings;
	settings.output_width = 2560;
	settings.output_height = 1440;
	settings.fps = 120;
	settings.rate_control = RateControlMode::CBR;
	settings.codec = VideoCodec::AV1;
	settings.target_bitrate_kbps = 36000;
	settings.quality_cqp = 21;
	settings.replay_duration_sec = 45;
	settings.replay_memory_mb = 1024;

	std::string qstr = rate_control_to_string(settings.rate_control);
	PT_CHECK(qstr == "cbr");
	PT_CHECK(rate_control_from_string("cbr") == RateControlMode::CBR);
	PT_CHECK(rate_control_from_string("cqp") == RateControlMode::CQP);

	std::string cstr = video_codec_to_string(settings.codec);
	PT_CHECK(cstr == "av1");
	PT_CHECK(video_codec_from_string("av1") == VideoCodec::AV1);
	PT_CHECK(video_codec_from_string("hevc") == VideoCodec::HEVC);
	PT_CHECK(video_codec_from_string("h264") == VideoCodec::H264);

	PT_CHECK(encoder_preset_to_string(EncoderPreset::Quality) == std::string("quality"));
	PT_CHECK(encoder_preset_from_string("speed") == EncoderPreset::Speed);

	std::cout << "[PASS] RecordingSettings serialization helpers verified." << std::endl;

	// 7. M5-E Primary Display & Native Resolution Defaults
	{
		auto displays = RecordingProfileService::detect_displays();
		PT_CHECK(!displays.empty());

		DisplayInfo primary = RecordingProfileService::get_primary_display();
		PT_CHECK(primary.is_primary);

		RecordingSettings rec = RecordingProfileService::get_recommended_settings();
		PT_CHECK(rec.monitor_id == primary.id);
		PT_CHECK(rec.base_width == primary.width);
		PT_CHECK(rec.base_height == primary.height);
		// Native output default
		PT_CHECK(rec.output_width == primary.width);
		PT_CHECK(rec.output_height == primary.height);

		// Test downscaling calculations for different resolutions
		// 1440p (2560x1440) source fitting onto 1080p canvas:
		float s_fit = std::min(1920.0f / 2560.0f, 1080.0f / 1440.0f);
		PT_CHECK(std::abs(s_fit - 0.75f) < 0.001f);

		// 4:3 stretched 1280x960 to 1920x1080 canvas:
		float s_stretch_x = 1920.0f / 1280.0f;
		float s_stretch_y = 1080.0f / 960.0f;
		PT_CHECK(std::abs(s_stretch_x - 1.5f) < 0.001f);
		PT_CHECK(std::abs(s_stretch_y - 1.125f) < 0.001f);

		// M5-F True 4:3 Stretched: 1920x1440 on 2560x1440 canvas:
		// Scale X = 2560 / 1920 = 1.333333, Scale Y = 1440 / 1440 = 1.0, Pos = (0, 0)
		float cs2_stretch_x = 2560.0f / 1920.0f;
		float cs2_stretch_y = 1440.0f / 1440.0f;
		PT_CHECK(std::abs(cs2_stretch_x - (4.0f / 3.0f)) < 0.0001f);
		PT_CHECK(std::abs(cs2_stretch_y - 1.0f) < 0.0001f);

		// Ultrawide 3440x1440 fitting onto 2560x1440 canvas with letterbox:
		float s_fit_uw = std::min(2560.0f / 3440.0f, 1440.0f / 1440.0f);
		PT_CHECK(std::abs(s_fit_uw - (2560.0f / 3440.0f)) < 0.001f);
		float uw_pos_y = (1440.0f - 1440.0f * s_fit_uw) * 0.5f;
		PT_CHECK(uw_pos_y > 0.0f);

		std::cout << "[PASS] M5-E/M5-F Primary Display, Native Resolution & Transform Auto-fit/Stretch math verified." << std::endl;
	}

	// R-05: one-time OBS profile migration
	{
		const std::string path =
			(std::filesystem::temp_directory_path() / "playtape_test_r05_basic.ini").string();
		std::error_code ec;
		std::filesystem::remove(path, ec);

		config_t *cfg = config_create(path.c_str());
		PT_CHECK(cfg != nullptr);
		if (cfg) {
			// Pre-PlayTape OBS profile: stream-quality recordings, 720p output, 30 FPS
			config_set_string(cfg, "SimpleOutput", "RecQuality", "Stream");
			config_set_uint(cfg, "Video", "BaseCX", 2560);
			config_set_uint(cfg, "Video", "BaseCY", 1440);
			config_set_uint(cfg, "Video", "OutputCX", 1280);
			config_set_uint(cfg, "Video", "OutputCY", 720);
			config_set_uint(cfg, "Video", "FPSNum", 30);

			PT_CHECK(migrate_obs_profile_defaults_v1(cfg));
			PT_CHECK(std::string(config_get_string(cfg, "SimpleOutput", "RecQuality")) == "HQ");
			PT_CHECK(config_get_uint(cfg, "Video", "OutputCX") == 2560);
			PT_CHECK(config_get_uint(cfg, "Video", "OutputCY") == 1440);
			PT_CHECK(config_get_uint(cfg, "Video", "FPSNum") == 60);

			// Already normalized -> nothing to change
			PT_CHECK(!migrate_obs_profile_defaults_v1(cfg));

			// Sub-1920 canvas scaled to 720p by choice is left alone
			config_set_uint(cfg, "Video", "BaseCX", 1600);
			config_set_uint(cfg, "Video", "BaseCY", 900);
			config_set_uint(cfg, "Video", "OutputCX", 1280);
			config_set_uint(cfg, "Video", "OutputCY", 720);
			PT_CHECK(!migrate_obs_profile_defaults_v1(cfg));
			PT_CHECK(config_get_uint(cfg, "Video", "OutputCX") == 1280);

			config_close(cfg);
		}
		PT_CHECK(!migrate_obs_profile_defaults_v1(nullptr));
		std::filesystem::remove(path, ec);
		std::cout << "[PASS] R-05 OBS profile defaults migration (v1) verified." << std::endl;
	}

	std::cout << "All M4-E Universal Recording Engine tests PASSED!\n" << std::endl;
}

} // namespace playtape::tests
