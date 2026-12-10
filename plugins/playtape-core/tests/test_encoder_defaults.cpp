#include "core/encoder_manager.hpp"
#include "core/recording_profile.hpp"
#include "core/path_utils.hpp"
#include "frontend/first_run_wizard.hpp"
#include <QComboBox>
#include "pt_check.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace playtape::tests {

void run_encoder_defaults_tests()
{
	std::cout << "\n=== Running M1-D Production Replay Defaults & Encoder Tests ===" << std::endl;

	// E-04: queries on a fresh manager detect lazily (no undetected empty list -> x264 fallback).
	{
		EncoderManager fresh;
		auto lazy_best = fresh.best_recommended_encoder();
		PT_CHECK(lazy_best.has_value());
		PT_CHECK(!fresh.available_encoders().empty());
		auto h264 = fresh.find_best_for_codec("h264");
		PT_CHECK(h264.has_value() && h264->is_hardware);
		PT_CHECK(fresh.find_by_any_id("h264_texture_amf").has_value());
		PT_CHECK(fresh.find_by_any_id("amd").has_value());
		PT_CHECK(!fresh.find_by_any_id("").has_value());
		PT_CHECK(!fresh.find_best_for_codec("x264").has_value());
		const auto preferred = fresh.highest_quality_hardware_encoder();
		PT_CHECK(preferred && preferred->is_hardware && preferred->is_av1);
		PT_CHECK(fresh.find_by_any_id("obs_nvenc_av1_tex").has_value());
		PT_CHECK(fresh.find_by_any_id("obs_qsv11_v2").has_value());
		std::cout << "[PASS] E-04 lazy encoder detection and lookup by simple/OBS id" << std::endl;
	}

	{
		frontend::FirstRunWizard wizard;
		auto *codecs = wizard.findChild<QComboBox *>("PlayTapeWizardHardwareEncoder");
		PT_CHECK(codecs != nullptr);
		if (codecs) {
			PT_CHECK(wizard.choices().video_codec == "av1");
			const int compatibility = codecs->findData(QStringLiteral("h264"));
			PT_CHECK(compatibility >= 0);
			codecs->setCurrentIndex(compatibility);
			PT_CHECK(wizard.choices().video_codec == "h264");
			PT_CHECK(wizard.recommended_choices().video_codec == "av1");
		}
	}

	auto &em = EncoderManager::instance();
	em.detect_encoders();

	// Test 1: Encoder detection run without crash
	const auto &encoders = em.available_encoders();
	std::cout << "[PASS] Encoders enumerated, count: " << encoders.size() << std::endl;

	// Test 2: Recommended defaults resolution & fps
	auto defaults = em.get_recommended_production_defaults();
	PT_CHECK(defaults.fps == 60);
	PT_CHECK(defaults.recording_format == "hybrid_mp4");
	PT_CHECK(defaults.recording_quality == "HQ");
	PT_CHECK(defaults.replay_buffer_seconds == 60);
	PT_CHECK(defaults.replay_buffer_max_mb >= 512);
	std::cout << "[PASS] Production defaults: " << defaults.output_width << "x" << defaults.output_height
		  << " @ " << defaults.fps << " FPS, format=" << defaults.recording_format
		  << ", quality=" << defaults.recording_quality
		  << ", RB=" << defaults.replay_buffer_seconds << "s" << std::endl;

	// Test 3: Best encoder selection logic (DEC-1: H.264 first)
	auto best = em.best_recommended_encoder();
	PT_CHECK(best.has_value());
	if (best) {
		PT_CHECK(!best->is_av1);
		PT_CHECK(!best->is_hevc);
	}
	auto recommended = core::RecordingProfileService::get_recommended_settings();
	PT_CHECK(recommended.codec == core::VideoCodec::H264);
	std::cout << "[PASS] Best recommended encoder: " << best->display_name
		  << " (simple_id: " << best->simple_name << ")" << std::endl;

	// Test 4: Profile generation to temporary directory
	// L-12: a non-ASCII folder passed as UTF-8, the way PlayTape stores paths.
	fs::path temp_dir = fs::temp_directory_path() / fs::path(u8"playtape_test_profile_m1d_ąćęłńóśźż");
	const std::string temp_dir_utf8 = playtape::core::to_utf8(temp_dir);
	std::error_code ec;
	fs::remove_all(temp_dir, ec);

	EncoderProfileOptions test_opts;
	test_opts.base_width = 1920;
	test_opts.base_height = 1080;
	test_opts.output_width = 1920;
	test_opts.output_height = 1080;
	test_opts.fps = 60;
	test_opts.recording_format = "hybrid_mp4";
	test_opts.recording_quality = "HQ";
	test_opts.encoder_simple_id = "amd_av1";
	test_opts.replay_buffer_seconds = 60;
	test_opts.output_path = "C:\\test\\output";

	bool created = EncoderManager::write_profile_ini(temp_dir_utf8, "PlayTape-Test", test_opts, false);
	PT_CHECK(created);
	PT_CHECK(fs::exists(temp_dir / "basic.ini"));

	// Verify content of generated ini
	std::ifstream in(temp_dir / "basic.ini");
	std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	PT_CHECK(content.find("Name=PlayTape-Test") != std::string::npos);
	PT_CHECK(content.find("RecFormat2=hybrid_mp4") != std::string::npos);
	PT_CHECK(content.find("RecQuality=HQ") != std::string::npos);
	PT_CHECK(content.find("RecEncoder=amd_av1") != std::string::npos);
	PT_CHECK(content.find("RecRBTime=60") != std::string::npos);
	PT_CHECK(content.find("BaseCX=1920") != std::string::npos);
	PT_CHECK(content.find("FPSCommon=60") != std::string::npos);
	std::cout << "[PASS] Generated profile basic.ini validated successfully" << std::endl;

	// Test 5: Overwrite safeguard (must return false when overwrite=false)
	bool overwrite_fail = EncoderManager::write_profile_ini(temp_dir_utf8, "PlayTape-Test", test_opts, false);
	PT_CHECK(!overwrite_fail);
	std::cout << "[PASS] Overwrite protection works as expected" << std::endl;

	// Clean up
	fs::remove_all(temp_dir, ec);

	std::cout << "All M1-D Production Replay Defaults & Encoder Tests PASSED!\n" << std::endl;
}

} // namespace playtape::tests
