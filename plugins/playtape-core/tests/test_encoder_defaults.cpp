#include "core/encoder_manager.hpp"
#include <cassert>
#include <iostream>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace playtape::tests {

void run_encoder_defaults_tests()
{
	std::cout << "\n=== Running M1-D Production Replay Defaults & Encoder Tests ===" << std::endl;

	auto &em = EncoderManager::instance();
	em.detect_encoders();

	// Test 1: Encoder detection run without crash
	const auto &encoders = em.available_encoders();
	std::cout << "[PASS] Encoders enumerated, count: " << encoders.size() << std::endl;

	// Test 2: Recommended defaults resolution & fps
	auto defaults = em.get_recommended_production_defaults();
	assert(defaults.fps == 60);
	assert(defaults.recording_format == "hybrid_mp4");
	assert(defaults.recording_quality == "HQ");
	assert(defaults.replay_buffer_seconds == 60);
	assert(defaults.replay_buffer_max_mb >= 512);
	std::cout << "[PASS] Production defaults: " << defaults.output_width << "x" << defaults.output_height
		  << " @ " << defaults.fps << " FPS, format=" << defaults.recording_format
		  << ", quality=" << defaults.recording_quality
		  << ", RB=" << defaults.replay_buffer_seconds << "s" << std::endl;

	// Test 3: Best encoder selection logic
	auto best = em.best_recommended_encoder();
	assert(best.has_value());
	std::cout << "[PASS] Best recommended encoder: " << best->display_name
		  << " (simple_id: " << best->simple_name << ")" << std::endl;

	// Test 4: Profile generation to temporary directory
	fs::path temp_dir = fs::temp_directory_path() / "playtape_test_profile_m1d";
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

	bool created = EncoderManager::write_profile_ini(temp_dir.string(), "PlayTape-Test", test_opts, false);
	assert(created);
	assert(fs::exists(temp_dir / "basic.ini"));

	// Verify content of generated ini
	std::ifstream in(temp_dir / "basic.ini");
	std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	assert(content.find("Name=PlayTape-Test") != std::string::npos);
	assert(content.find("RecFormat2=hybrid_mp4") != std::string::npos);
	assert(content.find("RecQuality=HQ") != std::string::npos);
	assert(content.find("RecEncoder=amd_av1") != std::string::npos);
	assert(content.find("RecRBTime=60") != std::string::npos);
	assert(content.find("BaseCX=1920") != std::string::npos);
	assert(content.find("FPSCommon=60") != std::string::npos);
	std::cout << "[PASS] Generated profile basic.ini validated successfully" << std::endl;

	// Test 5: Overwrite safeguard (must return false when overwrite=false)
	bool overwrite_fail = EncoderManager::write_profile_ini(temp_dir.string(), "PlayTape-Test", test_opts, false);
	assert(!overwrite_fail);
	std::cout << "[PASS] Overwrite protection works as expected" << std::endl;

	// Clean up
	fs::remove_all(temp_dir, ec);

	std::cout << "All M1-D Production Replay Defaults & Encoder Tests PASSED!\n" << std::endl;
}

} // namespace playtape::tests
