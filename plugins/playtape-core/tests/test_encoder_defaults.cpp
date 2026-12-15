#include "core/encoder_manager.hpp"
#include "core/recording_profile.hpp"
#include "frontend/first_run_wizard.hpp"
#include <QComboBox>
#include "pt_check.hpp"
#include <iostream>

namespace playtape::tests {

namespace {

void check_codec_aliases(const EncoderManager &manager)
{
	const auto h264 = manager.find_best_for_codec("h264");
	const auto avc = manager.find_best_for_codec("avc");
	PT_CHECK(h264 && avc && avc->simple_name == h264->simple_name);
	const auto h265 = manager.find_best_for_codec("h265");
	PT_CHECK(h265 && h265->is_hevc);
	const auto av1 = manager.find_best_for_codec("av1");
	PT_CHECK(av1 && av1->is_av1);
}

} // namespace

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
		check_codec_aliases(fresh);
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

	// Test 2: Best encoder selection logic (DEC-1: H.264 first)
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

	std::cout << "All M1-D Production Replay Defaults & Encoder Tests PASSED!\n" << std::endl;
}

} // namespace playtape::tests
