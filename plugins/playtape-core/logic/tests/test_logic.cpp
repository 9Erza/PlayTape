// T-02: unit tests for playtape-logic. Pure C++, runs on Windows and Linux.
#include "pt_check.hpp"
#include "playtape/logic/aspect_fit.hpp"
#include "playtape/logic/audio_channels.hpp"
#include <cmath>
#include <string_view>
#include "playtape/logic/capture_deck.hpp"
#include "playtape/logic/capture_source_plan.hpp"
#include "playtape/logic/clip_naming.hpp"
#include "playtape/logic/clock_text.hpp"
#include "playtape/logic/data_dir.hpp"
#include "playtape/logic/disk_space.hpp"
#include "playtape/logic/encoder_selection.hpp"
#include "playtape/logic/export_estimate.hpp"
#include "playtape/logic/export_recovery.hpp"
#include "playtape/logic/filmstrip.hpp"
#include "playtape/logic/timeline_view.hpp"
#include "playtape/logic/library_cleanup.hpp"
#include "playtape/logic/library_selection.hpp"
#include "playtape/logic/bookmarks.hpp"
#include "playtape/logic/game_identity.hpp"
#include "playtape/logic/game_session.hpp"
#include "playtape/logic/grid_layout.hpp"
#include "playtape/logic/launcher_metadata.hpp"
#include "playtape/logic/highlight_rules.hpp"
#include "playtape/logic/obs_video_settings.hpp"
#include "playtape/logic/quality_preset.hpp"
#include "playtape/logic/recording_math.hpp"
#include "playtape/logic/capture_tick.hpp"
#include "playtape/logic/editor_keys.hpp"
#include "playtape/logic/resolution_choice.hpp"
#include "playtape/logic/replay_status.hpp"
#include "playtape/logic/session_summary.hpp"
#include "playtape/logic/share_export.hpp"
#include "playtape/logic/short_clip.hpp"
#include "playtape/logic/studio_source.hpp"
#include "playtape/logic/ui_tour_fixture.hpp"
#include "playtape/logic/user_games.hpp"
#include "playtape/logic/vdf_parser.hpp"
#include "playtape/logic/version_compare.hpp"
#include "playtape/logic/window_string.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string>

using namespace playtape;
using namespace playtape::logic;

void run_parser_tests(); // test_parsers.cpp

static void test_vdf_parser()
{
	const std::string vdf = R"("libraryfolders"
{
	"0"
	{
		"path"		"C:\\Program Files (x86)\\Steam"   // comment
		"label"		""
	}
	"1"
	{
		"path"		"D:\\SteamLibrary"
	}
})";
	auto kvs = parse_vdf_key_values(vdf);
	int paths = 0;
	for (const auto &[k, v] : kvs) {
		if (k == "path") {
			++paths;
		}
	}
	PT_CHECK(paths == 2);
	PT_CHECK(!kvs.empty() && kvs.front().first == "path");

	const std::string acf = R"("AppState"
{
	"appid"		"730"
	"name"		"Counter-Strike 2"
	"installdir"		"Counter-Strike Global Offensive"
})";
	auto app = parse_vdf_key_values(acf);
	PT_CHECK(app.size() == 3);
	PT_CHECK(app[0].first == "appid" && app[0].second == "730");
	PT_CHECK(app[1].second == "Counter-Strike 2");

	PT_CHECK(trim_tokens("  \"hello\"  ") == "hello");

	const std::string item = R"({"DisplayName": "Fortnite", "InstallLocation": "C:\\Epic\\Fortnite", "LaunchExecutable": "FortniteGame/Binaries/Win64/FortniteClient-Win64-Shipping.exe"})";
	PT_CHECK(extract_json_string_field(item, "DisplayName") == "Fortnite");
	PT_CHECK(extract_json_string_field(item, "InstallLocation") == "C:\\Epic\\Fortnite");
	PT_CHECK(extract_json_string_field(item, "Missing").empty());
	std::cout << "[PASS] logic: VDF/ACF and Epic manifest parsing" << std::endl;
}

static void test_version_compare()
{
	PT_CHECK(is_newer_version("0.12.0", 1200, "0.11.0", 1100));
	PT_CHECK(!is_newer_version("0.10.0", 1000, "0.11.0", 1100));
	PT_CHECK(!is_newer_version("0.11.0", 1100, "0.11.0", 1100));
	PT_CHECK(is_newer_version("0.11.0", 1101, "0.11.0", 1100));
	PT_CHECK(is_newer_version("1.0.0", 0, "0.99.99-m9", 9999));
	const SemVer sv = parse_semver("0.18.2-m5f");
	PT_CHECK(sv.major == 0 && sv.minor == 18 && sv.patch == 2);
	PT_CHECK(is_prerelease_version("0.20.0-alpha.1"));
	PT_CHECK(is_prerelease_version("0.19.0-m12"));
	PT_CHECK(is_prerelease_version("v1.0.0-rc.1"));
	PT_CHECK(!is_prerelease_version("0.19.0"));
	PT_CHECK(!is_prerelease_version("v1.0.0"));
	PT_CHECK(!is_prerelease_version("1.0.0+build.5"));
	PT_CHECK(!is_prerelease_version(""));
	std::cout << "[PASS] logic: semver comparison" << std::endl;
}

static void test_window_string()
{
	PT_CHECK(format_obs_window_string("Call of Duty: HQ", "Class", "cod.exe") == "Call of Duty#3A HQ:Class:cod.exe");
	PT_CHECK(format_obs_window_string("", "", "cs2.exe") == "::cs2.exe");
	PT_CHECK(encode_obs_window_field("#3A") == "#223A");
	std::cout << "[PASS] logic: OBS window string encoding" << std::endl;
}

static void test_recording_math()
{
	// Canonical points come straight from the reference table.
	PT_CHECK(calculate_cbr_bitrate_kbps(1920, 1080, 60, VideoCodec::AV1) == 12000);
	PT_CHECK(calculate_cbr_bitrate_kbps(1920, 1080, 60, VideoCodec::HEVC) == 15000);
	PT_CHECK(calculate_cbr_bitrate_kbps(1920, 1080, 60, VideoCodec::H264) == 18000);
	PT_CHECK(calculate_cbr_bitrate_kbps(1280, 720, 30, VideoCodec::AV1) == 4000);
	PT_CHECK(calculate_cbr_bitrate_kbps(0, 0, 0, VideoCodec::AV1) == 12000); // defaults to 1080p60

	// Non-canonical resolution stays between the neighbouring tiers and is rounded to 250 kbps.
	const uint32_t mid = calculate_cbr_bitrate_kbps(1600, 900, 60, VideoCodec::AV1);
	PT_CHECK(mid > 6000 && mid < 12000);
	PT_CHECK(mid % 250 == 0);

	// Replay memory: 300 s at 12 Mbps CBR = 300 * (12000 + 320) / 8192 * 1.25 = 563.96 MB.
	PT_CHECK(calculate_recommended_replay_memory_mb(300, 12000, RateControlMode::CBR, 1920, 1080, 60,
						       VideoCodec::AV1) == 564);
	PT_CHECK(calculate_recommended_replay_memory_mb(0, 0, RateControlMode::CQP) == 256);

	// Resolution helpers.
	const auto scaled = downscale_preserving_aspect(2560, 1440, 1080);
	PT_CHECK(scaled.first == 1920 && scaled.second == 1080);
	PT_CHECK(downscale_preserving_aspect(1920, 1080, 2160).first == 1920); // never upscale
	const auto resolutions = get_standard_resolutions(2560, 1440);
	PT_CHECK(resolutions.size() == 3);
	PT_CHECK(resolutions.front().first == 2560 && resolutions.front().second == 1440);
	PT_CHECK(is_ultrawide(3440, 1440));
	PT_CHECK(!is_ultrawide(1920, 1080));

	std::cout << "[PASS] logic: recording math" << std::endl;
}

static EditorKeyState editor_with_clip()
{
	EditorKeyState state;
	state.has_clip = true;
	return state;
}

static void test_auto_fit_trigger()
{
	using namespace playtape::logic;
	AutoFitInput in;
	in.auto_fit_enabled = true;
	in.last_width = in.width = 1920;
	in.last_height = in.height = 1080;
	in.was_hooked = true;
	PT_CHECK(!needs_auto_fit(in)); // same size, already fitted
	in.was_hooked = false;
	PT_CHECK(needs_auto_fit(in));  // first hook
	in.was_hooked = true;
	in.width = 1280;
	PT_CHECK(needs_auto_fit(in));  // width changed
	in.width = 1920;
	in.height = 720;
	PT_CHECK(needs_auto_fit(in));  // height changed
	in.manual_aspect = true;
	PT_CHECK(!needs_auto_fit(in)); // the user owns the transform
	in.manual_aspect = false;
	in.auto_fit_enabled = false;
	PT_CHECK(!needs_auto_fit(in));
}

static void test_capture_lost_debounce()
{
	using namespace playtape::logic;
	PT_CHECK(capture_lost_notice_due(1000, 0));
	PT_CHECK(!capture_lost_notice_due(1000, 1000 - kCaptureLostDebounceSec + 1));
	PT_CHECK(capture_lost_notice_due(1000, 1000 - kCaptureLostDebounceSec));
}

static void test_editor_key_steps()
{
	const EditorKeyState idle = editor_with_clip();
	PT_CHECK(resolve_editor_key(EditorKey::Space, idle).action == EditorAction::TogglePlay);
	PT_CHECK(resolve_editor_key(EditorKey::MarkIn, idle).action == EditorAction::MarkIn);
	PT_CHECK(resolve_editor_key(EditorKey::MarkOut, idle).action == EditorAction::MarkOut);
	PT_CHECK(resolve_editor_key(EditorKey::Home, idle).action == EditorAction::JumpIn);
	PT_CHECK(resolve_editor_key(EditorKey::End, idle).action == EditorAction::JumpOut);

	// Arrows step 1 s, Shift makes it 5 s; J always goes back 5 s.
	auto left = resolve_editor_key(EditorKey::Left, idle);
	PT_CHECK(left.action == EditorAction::SeekStep && left.step == StepSize::Second && left.direction == -1);
	EditorKeyState shifted = idle;
	shifted.shift = true;
	auto right = resolve_editor_key(EditorKey::Right, shifted);
	PT_CHECK(right.step == StepSize::FiveSeconds && right.direction == 1);
	auto back5 = resolve_editor_key(EditorKey::Back5, idle);
	PT_CHECK(back5.step == StepSize::FiveSeconds && back5.direction == -1);

}

static void test_editor_key_playback()
{
	const EditorKeyState idle = editor_with_clip();
	// K pauses only while playing, L plays only while paused; both are swallowed otherwise.
	EditorKeyState playing = idle;
	playing.playing = true;
	PT_CHECK(resolve_editor_key(EditorKey::Pause, playing).action == EditorAction::TogglePlay);
	auto pause_idle = resolve_editor_key(EditorKey::Pause, idle);
	PT_CHECK(pause_idle.handled && pause_idle.action == EditorAction::None);
	PT_CHECK(resolve_editor_key(EditorKey::Play, idle).action == EditorAction::TogglePlay);
	auto play_playing = resolve_editor_key(EditorKey::Play, playing);
	PT_CHECK(play_playing.handled && play_playing.action == EditorAction::None);

	// Frame steps pause playback first.
	auto frame = resolve_editor_key(EditorKey::FrameNext, playing);
	PT_CHECK(frame.step == StepSize::Frame && frame.direction == 1 && frame.pause_first);
	PT_CHECK(!resolve_editor_key(EditorKey::FramePrev, idle).pause_first);

}

static void test_editor_key_exit()
{
	const EditorKeyState idle = editor_with_clip();
	// Ctrl+E exports; plain E is not handled.
	EditorKeyState ctrl = idle;
	ctrl.ctrl = true;
	PT_CHECK(resolve_editor_key(EditorKey::Export, ctrl).action == EditorAction::Export);
	PT_CHECK(!resolve_editor_key(EditorKey::Export, idle).handled);

	// Escape cancels a running export, otherwise closes the editor, even without a clip.
	EditorKeyState exporting = idle;
	exporting.exporting = true;
	PT_CHECK(resolve_editor_key(EditorKey::Escape, exporting).action == EditorAction::CancelExport);
	PT_CHECK(resolve_editor_key(EditorKey::Escape, idle).action == EditorAction::Close);
	PT_CHECK(resolve_editor_key(EditorKey::Escape, EditorKeyState{}).action == EditorAction::Close);

	// No clip loaded: every other key goes to the base widget. Unknown keys too.
	PT_CHECK(!resolve_editor_key(EditorKey::Space, EditorKeyState{}).handled);
	PT_CHECK(!resolve_editor_key(EditorKey::Other, idle).handled);
}

static void test_resolution_choice()
{
	// QA-09b: resolution labels and which entry survives a display change.
	PT_CHECK(resolution_tag(2560, 1440, 2560, 1440) == ResolutionTag::Native);
	PT_CHECK(resolution_tag(1920, 1080, 2560, 1440) == ResolutionTag::FullHd);
	PT_CHECK(resolution_tag(1280, 720, 2560, 1440) == ResolutionTag::Hd720);
	PT_CHECK(resolution_tag(2560, 1440, 3840, 2160) == ResolutionTag::Qhd);
	PT_CHECK(resolution_tag(3840, 2160, 3840, 2160) == ResolutionTag::Native);
	PT_CHECK(resolution_tag(3840, 2160, 5120, 2880) == ResolutionTag::Uhd);
	PT_CHECK(resolution_tag(1600, 900, 2560, 1440) == ResolutionTag::None);
	PT_CHECK(resolution_tag(1920, 1080, 1920, 1080) == ResolutionTag::Native); // native wins over the tier
	const std::vector<std::pair<uint32_t, uint32_t>> offered = {{2560, 1440}, {1920, 1080}, {1280, 720}};
	PT_CHECK(resolution_index_to_keep(offered, {1920, 1080}, {2560, 1440}) == 1);
	PT_CHECK(resolution_index_to_keep(offered, {2560, 1440}, {2560, 1440}) == 0); // previous = native: stay native
	PT_CHECK(resolution_index_to_keep(offered, {1024, 768}, {2560, 1440}) == 0);   // no longer offered
	PT_CHECK(resolution_index_to_keep(offered, {0, 0}, {2560, 1440}) == 0);        // nothing selected before
	PT_CHECK(resolution_index_to_keep({}, {1920, 1080}, {2560, 1440}) == 0);
	PT_CHECK(!has_odd_dimension(1920, 1080));
	PT_CHECK(has_odd_dimension(1921, 1080) && has_odd_dimension(1920, 1079));
	std::cout << "[PASS] logic: resolution choice (QA-09b)" << std::endl;
}

static void test_aspect_fit()
{
	// 4:3 source in a 16:9 canvas.
	const auto fit = compute_fit_transform(AspectRatioMode::Fit, 1920.0f, 1080.0f, 1280, 960);
	PT_CHECK(fit.apply);
	PT_CHECK(fit.scale_x == 1.125f && fit.scale_y == 1.125f);
	PT_CHECK(fit.pos_x == 240.0f && fit.pos_y == 0.0f);

	const auto fill = compute_fit_transform(AspectRatioMode::Fill, 1920.0f, 1080.0f, 1280, 960);
	PT_CHECK(fill.apply);
	PT_CHECK(fill.scale_x == 1.5f && fill.scale_y == 1.5f);
	PT_CHECK(fill.pos_y < 0.0f);

	const auto stretch = compute_fit_transform(AspectRatioMode::Stretch, 1920.0f, 1080.0f, 1280, 960);
	PT_CHECK(stretch.apply);
	PT_CHECK(stretch.scale_x == 1.5f && stretch.scale_y == 1.125f);
	PT_CHECK(stretch.pos_x == 0.0f && stretch.pos_y == 0.0f);

	const auto manual = compute_fit_transform(AspectRatioMode::Manual, 1920.0f, 1080.0f, 1280, 960);
	PT_CHECK(!manual.apply);

	// Zero source size means "same as canvas".
	const auto same = compute_fit_transform(AspectRatioMode::Fit, 1920.0f, 1080.0f, 0, 0);
	PT_CHECK(same.apply && same.scale_x == 1.0f && same.pos_x == 0.0f);
	std::cout << "[PASS] logic: aspect fit" << std::endl;
}

static void test_game_identity_and_session()
{
	GameIdentity id;
	PT_CHECK(!id.is_valid());
	id.pid = 42;
	id.creation_time = 1234;
	id.exe_name = "cs2.exe";
	id.game_name = "Counter-Strike 2";
	PT_CHECK(id.is_valid());
	PT_CHECK(id.matches_process(42, 1234));
	PT_CHECK(id.matches_process(42, 0)); // zero creation time means "unknown"
	PT_CHECK(!id.matches_process(42, 9999));
	PT_CHECK(!id.matches_process(7, 1234));
	PT_CHECK(id.to_string().find("cs2.exe") != std::string::npos);

	GameIdentity other = id;
	PT_CHECK(other == id);
	other.game_name = "Other";
	PT_CHECK(other != id);

	GameSessionInfo session;
	PT_CHECK(session.state == GameSessionState::NotRunning);
	PT_CHECK(!session.has_active_game());
	session.start(id);
	PT_CHECK(session.state == GameSessionState::GameRunningForeground);
	PT_CHECK(session.has_active_game());
	PT_CHECK(session.duration_seconds() >= 0);
	PT_CHECK(session.duration_formatted().size() == 8);
	session.set_state(GameSessionState::GameExited);
	PT_CHECK(!session.has_active_game());
	session.reset();
	PT_CHECK(session.state == GameSessionState::NotRunning);
	PT_CHECK(!session.identity.is_valid());
	std::cout << "[PASS] logic: game identity and session state machine" << std::endl;
}

static void test_highlight_rules()
{
	HighlightRulesEngine engine;
	PT_CHECK(engine.get_all_rules().size() == 11); // 4 CS2 + 4 LoL + 3 Dota 2 (SC-08)

	GameEvent cs2;
	cs2.game_name = "Counter-Strike 2";
	cs2.type = GameEventType::MultiKill;
	cs2.subtype = "DoubleKill";
	cs2.streak_count = 2;

	auto match = engine.evaluate_event(cs2, 100000);
	PT_CHECK(match.has_value());
	PT_CHECK(match->id == "cs2_multikill");
	PT_CHECK(match->priority == 8);

	// Cooldown blocks the same rule for 20 s.
	PT_CHECK(!engine.evaluate_event(cs2, 102000).has_value());
	PT_CHECK(engine.evaluate_event(cs2, 125000).has_value());

	GameEvent lol;
	lol.game_name = "League of Legends";
	lol.type = GameEventType::Objective;
	lol.subtype = "Baron";
	auto baron = engine.evaluate_event(lol, 130000);
	PT_CHECK(baron.has_value());
	PT_CHECK(baron->id == "lol_objective");

	// A disabled rule never matches.
	GameEvent kill;
	kill.game_name = "Counter-Strike 2";
	kill.type = GameEventType::Kill;
	PT_CHECK(!engine.evaluate_event(kill, 200000).has_value());
	std::cout << "[PASS] logic: highlight rules" << std::endl;
}

static void test_capture_source_plan()
{
	// Empty scene: PlayTape creates its own source.
	auto plan = plan_capture_source({}, "window_capture");
	PT_CHECK(plan.action == CaptureSourcePlan::Action::Create);
	PT_CHECK(plan.managed_index == -1);

	// A user's manual monitor_capture must never be selected or counted as ours.
	const std::vector<CaptureSourceEntry> foreign = {{"monitor_capture", false}};
	plan = plan_capture_source(foreign, "window_capture");
	PT_CHECK(plan.action == CaptureSourcePlan::Action::Create);
	PT_CHECK(plan.managed_index == -1);
	PT_CHECK(plan.foreign_capture_sources == 1);

	// Same kind: reuse and update.
	const std::vector<CaptureSourceEntry> same = {{"monitor_capture", false}, {"window_capture", true}};
	plan = plan_capture_source(same, "window_capture");
	PT_CHECK(plan.action == CaptureSourcePlan::Action::Reuse);
	PT_CHECK(plan.managed_index == 1);
	PT_CHECK(plan.foreign_capture_sources == 1);

	// Other kind: replace only our source.
	const std::vector<CaptureSourceEntry> other = {{"monitor_capture", true}, {"window_capture", false}};
	plan = plan_capture_source(other, "window_capture");
	PT_CHECK(plan.action == CaptureSourcePlan::Action::Replace);
	PT_CHECK(plan.managed_index == 0);
	PT_CHECK(plan.foreign_capture_sources == 1);

	PT_CHECK(!is_capture_source_id("game_capture")); // removed source type
	PT_CHECK(is_capture_source_id("window_capture"));
	PT_CHECK(!is_capture_source_id("image_source"));
	std::cout << "[PASS] logic: capture source plan (C-03)" << std::endl;
}

static void test_audio_channels()
{
	// AU-01: never collide with OBS global audio channels 1-6.
	PT_CHECK(kAudioChannelSystem > 6);
	PT_CHECK(kAudioChannelGame > 6);
	PT_CHECK(kAudioChannelMic > 6);
	PT_CHECK(kAudioChannelSystem != kAudioChannelGame);
	PT_CHECK(kAudioChannelGame != kAudioChannelMic);
	PT_CHECK(std::size(kLegacyAudioChannels) == 3);

	PT_CHECK(is_playtape_audio_source_name("PlayTape Game Audio"));
	PT_CHECK(is_playtape_audio_source_name("PlayTape Microphone"));
	PT_CHECK(!is_playtape_audio_source_name("Desktop Audio"));
	PT_CHECK(!is_playtape_audio_source_name("PlayTape")); // no space: user source
	std::cout << "[PASS] logic: audio channels (AU-01)" << std::endl;
}

static void test_audio_rules()
{
	PT_CHECK(std::string_view(playtape::logic::mic_filter_name("limiter_filter")) == "PlayTape_Limiter");
	PT_CHECK(std::string_view(playtape::logic::mic_filter_name("noise_gate_filter")) == "PlayTape_NoiseGate");
	PT_CHECK(playtape::logic::mic_filter_name("unknown") == nullptr);

	const auto standard = playtape::logic::mixer_routing(false);
	PT_CHECK(standard.game == 1 && standard.mic == 1 && standard.system == 1);
	const auto multi = playtape::logic::mixer_routing(true);
	PT_CHECK(multi.game == 3 && multi.mic == 5 && multi.system == 1);

	PT_CHECK(playtape::logic::sanitize_level_db(-12.5f) == -12.5f);
	PT_CHECK(playtape::logic::sanitize_level_db(-90.0f) == -60.0f);
	PT_CHECK(playtape::logic::sanitize_level_db(-INFINITY) == -60.0f);
	PT_CHECK(playtape::logic::sanitize_level_db(NAN) == -60.0f);
	PT_CHECK(playtape::logic::is_clipping_peak(-0.1f) && !playtape::logic::is_clipping_peak(-3.0f));

	PT_CHECK(playtape::logic::hotkey_muted_state(true, false, true) == 0);
	PT_CHECK(playtape::logic::hotkey_muted_state(true, false, false) == 1);
	PT_CHECK(playtape::logic::hotkey_muted_state(false, true, true) == 1);
	PT_CHECK(playtape::logic::hotkey_muted_state(false, true, false) == 0);
	PT_CHECK(playtape::logic::hotkey_muted_state(false, false, true) == -1);
}

static void test_encoder_selection()
{
	RecordingEncoderConfig simple;
	simple.output_mode = "Simple";
	simple.simple_rec_quality = "HQ";
	simple.simple_rec_encoder = "amd_av1";
	simple.simple_stream_encoder = "x264";
	PT_CHECK(resolve_recording_encoder_id(simple) == "amd_av1");

	simple.simple_rec_quality = "Stream"; // "same as stream" uses the streaming encoder
	PT_CHECK(resolve_recording_encoder_id(simple) == "x264");

	simple.simple_rec_quality = "Lossless";
	PT_CHECK(resolve_recording_encoder_id(simple).empty());

	RecordingEncoderConfig missing_mode; // OBS treats a missing Mode as Simple
	missing_mode.simple_rec_quality = "HQ";
	missing_mode.simple_rec_encoder = "nvenc";
	PT_CHECK(resolve_recording_encoder_id(missing_mode) == "nvenc");

	RecordingEncoderConfig adv;
	adv.output_mode = "Advanced";
	adv.adv_rec_encoder = "none";
	adv.adv_stream_encoder = "h264_texture_amf";
	PT_CHECK(resolve_recording_encoder_id(adv) == "h264_texture_amf");
	adv.adv_rec_encoder = "jim_av1_nvenc";
	PT_CHECK(resolve_recording_encoder_id(adv) == "jim_av1_nvenc");

	PT_CHECK(codec_of_encoder_id("amd") == "h264");
	PT_CHECK(codec_of_encoder_id("x264") == "h264");
	PT_CHECK(codec_of_encoder_id("obs_x264") == "h264");
	PT_CHECK(codec_of_encoder_id("h264_texture_amf") == "h264");
	PT_CHECK(codec_of_encoder_id("amd_hevc") == "hevc");
	PT_CHECK(codec_of_encoder_id("h265_texture_amf") == "hevc");
	PT_CHECK(codec_of_encoder_id("nvenc_av1") == "av1");
	PT_CHECK(codec_of_encoder_id("av1_texture_amf") == "av1");
	PT_CHECK(codec_of_encoder_id("").empty());
	PT_CHECK(codec_of_encoder_id("ffmpeg_aac").empty());
	// A running encoder rerouted by OBS is still the hardware one; x264 stays x264.
	PT_CHECK(texture_encoder_of("h264_fallback_amf") == "h264_texture_amf");
	PT_CHECK(texture_encoder_of("obs_nvenc_av1_soft") == "obs_nvenc_av1_tex");
	PT_CHECK(texture_encoder_of("obs_x264") == "obs_x264");
	std::cout << "[PASS] logic: recording encoder resolution (E-04)" << std::endl;

	PT_CHECK(short_gpu_name("AMD Radeon RX 9070 XT") == "Radeon RX 9070 XT");
	PT_CHECK(short_gpu_name("NVIDIA GeForce RTX 4070 SUPER") == "GeForce RTX 4070 SUPER");
	PT_CHECK(short_gpu_name("Intel(R) Arc(TM) A770 Graphics") == "Intel Arc A770 Graphics");
	PT_CHECK(short_gpu_name("  Intel(R) UHD Graphics 770 ") == "Intel UHD Graphics 770");
	PT_CHECK(short_gpu_name("").empty());
	std::cout << "[PASS] logic: short GPU name (UX-08)" << std::endl;
}

static void test_replay_status()
{
	PT_CHECK(replay_status_kind(false, false, true) == ReplayStatusKind::WaitingForGame);
	PT_CHECK(replay_status_kind(false, false, false) == ReplayStatusKind::Off);
	PT_CHECK(replay_status_kind(true, false, true) == ReplayStatusKind::Buffering);
	PT_CHECK(replay_status_kind(true, false, false) == ReplayStatusKind::Buffering); // manual start
	PT_CHECK(replay_status_kind(true, true, true) == ReplayStatusKind::Saving);
	PT_CHECK(replay_status_kind(false, true, false) == ReplayStatusKind::Saving);
	std::cout << "[PASS] logic: replay status kind (UX-09)" << std::endl;
}

// A++: the capture bar draws the real marks as ages before now.
static void test_bookmark_ages()
{
	BookmarkLog log;
	const long long now = 1'000'000;
	log.add(now - 8'000);
	PT_CHECK(log.ages_seconds(now) == std::vector<double>{8.0});
}

// A++: the mockup library uses its own pictures and titles, still with silent sound.
static void test_ui_tour_design_clips()
{
	const auto design = tour_design_clips("C:/art");
	PT_CHECK(design.size() == 9 && design[0].title == "Clutch 1v3 na Mirage");
	const auto english = tour_design_clips("C:/art", true);
	PT_CHECK(english.size() == 9 && english[0].title == "Clutch 1v3 on Mirage" && english[8].title == "Boarding the station");
	PT_CHECK(english[1].title == design[1].title); // titles that are the same in both languages stay
	const auto still = tour_sample_ffmpeg_args(design[0], "C:/t/out.mp4");
	PT_CHECK(std::find(still.begin(), still.end(), "C:/art/generated.png") != still.end());
	PT_CHECK(std::find(still.begin(), still.end(), "anullsrc=channel_layout=stereo:sample_rate=48000") != still.end());
}

static void test_capture_deck_states()
{
	PT_CHECK(deck_kind({true, false, false, true, false}) == DeckKind::Buffering);
	PT_CHECK(deck_kind({false, false, false, true, false}) == DeckKind::Waiting);
	PT_CHECK(deck_kind({false, false, false, false, false}) == DeckKind::Off);
	PT_CHECK(deck_kind({true, true, true, true, true}) == DeckKind::Saving); // the write in flight wins
	PT_CHECK(deck_kind({true, false, true, true, false}) == DeckKind::SaveFailed);
	PT_CHECK(deck_kind({false, false, true, true, false}) == DeckKind::Waiting); // stale failure, no buffer
	PT_CHECK(deck_kind({true, false, true, true, true}) == DeckKind::LowDisk);
	PT_CHECK(!deck_is_compact(1440, true));
	PT_CHECK(deck_is_compact(1359, true));
	PT_CHECK(deck_is_compact(1920, false));
	std::cout << "[PASS] logic: capture deck states" << std::endl;
}

static void test_capture_deck_geometry()
{
	PT_CHECK((tape_tick_seconds(120) == std::array<int, 4>{120, 90, 60, 30}));
	const auto marks = tape_mark_positions({0.0, 60.0, 120.0, 121.0, -1.0}, 120.0);
	PT_CHECK((marks == std::vector<double>{1.0, 0.5, 0.0}));
	PT_CHECK(tape_mark_positions({1.0}, 0.0).empty());
	PT_CHECK(session_panel_width(1179) == 0 && session_panel_width(1280) == 324 && session_panel_width(1440) == 424);
	PT_CHECK(session_panel_width(1920) == 440);
	PT_CHECK(recent_clip_columns(100) == 1);
	PT_CHECK(recent_clip_columns(899) == 4);  // 1024 px window
	PT_CHECK(recent_clip_columns(1156) == 5); // 1280 px window
	PT_CHECK(recent_clip_columns(1300) == 5); // 1440 px window
	PT_CHECK(recent_clip_columns(1780) == 6); // 1920 px window
	std::cout << "[PASS] logic: capture deck and Start page geometry" << std::endl;
}

static void test_obs_video_settings()
{
	PT_CHECK(obs_fps_from_config(0, "60", 0, 0, 0) == 60);
	PT_CHECK(obs_fps_from_config(0, "29.97", 0, 0, 0) == 30);
	PT_CHECK(obs_fps_from_config(0, "", 0, 0, 0) == 0);
	PT_CHECK(obs_fps_from_config(0, "abc", 0, 0, 0) == 0);
	PT_CHECK(obs_fps_from_config(1, "", 144, 0, 0) == 144);
	PT_CHECK(obs_fps_from_config(2, "", 0, 60000, 1001) == 60);
	PT_CHECK(obs_fps_from_config(2, "", 0, 120, 0) == 0);
	std::cout << "[PASS] logic: OBS FPS config parsing (R-09)" << std::endl;
}

static void test_grid_layout()
{
	// 1104 px viewport, 270 px cards: 3 columns before (empty strip), still 3 but evenly spread up to 40 px.
	auto fit = fit_grid(1104, 270, 16, 40);
	PT_CHECK(fit.columns == 3);
	PT_CHECK(fit.spacing == 40);
	fit = fit_grid(1166, 270, 16, 40); // exactly 4 * 270 + 3 * 16 = 1128 <= 1166
	PT_CHECK(fit.columns == 4);
	PT_CHECK(fit.spacing >= 16 && fit.spacing <= 40);
	PT_CHECK(4 * 270 + 3 * fit.spacing <= 1166);
	fit = fit_grid(200, 270, 16, 40);
	PT_CHECK(fit.columns == 1);
	fit = fit_grid(556, 270, 16, 40); // 2 * 270 + 16 = 556
	PT_CHECK(fit.columns == 2 && fit.spacing == 16);
	std::cout << "[PASS] logic: clip grid fit (L-08a)" << std::endl;

	PT_CHECK(date_group_for_days_ago(0) == DateGroup::Today);
	PT_CHECK(date_group_for_days_ago(-2) == DateGroup::Today);
	PT_CHECK(date_group_for_days_ago(1) == DateGroup::Yesterday);
	PT_CHECK(date_group_for_days_ago(2) == DateGroup::LastWeek);
	PT_CHECK(date_group_for_days_ago(6) == DateGroup::LastWeek);
	PT_CHECK(date_group_for_days_ago(7) == DateGroup::LastMonth);
	PT_CHECK(date_group_for_days_ago(30) == DateGroup::LastMonth);
	PT_CHECK(date_group_for_days_ago(31) == DateGroup::Older);
	std::cout << "[PASS] logic: library date groups (L-08b)" << std::endl;
}

static void test_clock_text_and_zoom_level()
{
	PT_CHECK(format_clock(12400, 1, ',') == "0:12,4");
	PT_CHECK(format_clock(12400, 3, '.') == "0:12.400");
	PT_CHECK(format_clock(42000, 0, ',') == "0:42");
	PT_CHECK(format_clock(3723000, 0, ',') == "1:02:03");
	PT_CHECK(format_clock(-5, 1, ',') == "0:00,0");

	TimelineView view;
	view.reset(60000);
	PT_CHECK(view.zoom_level() == 0);
	view.set_zoom_level(100, 30000);
	PT_CHECK(view.span_ms == TimelineView::kMinSpanMs && view.zoom_level() == 100);
	view.set_zoom_level(50, 30000);
	PT_CHECK(view.zoom_level() == 50);
	view.set_zoom_level(0, 30000);
	PT_CHECK(!view.zoomed());
}

static void test_session_summary()
{
	PT_CHECK(polish_plural(1) == PluralForm::One);
	PT_CHECK(polish_plural(2) == PluralForm::Few);
	PT_CHECK(polish_plural(4) == PluralForm::Few);
	PT_CHECK(polish_plural(5) == PluralForm::Many);
	PT_CHECK(polish_plural(12) == PluralForm::Many);
	PT_CHECK(polish_plural(14) == PluralForm::Many);
	PT_CHECK(polish_plural(22) == PluralForm::Few);
	PT_CHECK(polish_plural(25) == PluralForm::Many);
	PT_CHECK(polish_plural(0) == PluralForm::Many);
	PT_CHECK(format_session_length(45) == "45 s");
	PT_CHECK(format_session_length(12 * 60 + 30) == "12 min");
	PT_CHECK(format_session_length(3600 + 12 * 60) == "1 h 12 min");
	PT_CHECK(format_size_short(180ULL * 1024 * 1024) == "180 MB");
	PT_CHECK(format_size_short(1536ULL * 1024 * 1024) == "1.5 GB");
	std::cout << "[PASS] logic: session summary formatting (S-01)" << std::endl;

	PT_CHECK(estimate_trimmed_bytes(100, 60000, 0, 30000) == 50);
	PT_CHECK(estimate_trimmed_bytes(100, 60000, 30000, 30000) == 0);
	PT_CHECK(estimate_trimmed_bytes(100, 60000, -5, 90000) == 100); // clamped to the clip
	PT_CHECK(estimate_trimmed_bytes(100, 0, 0, 1000) == 0);
	PT_CHECK(estimate_trimmed_bytes(10ULL * 1024 * 1024 * 1024, 120000, 0, 60000) == 5ULL * 1024 * 1024 * 1024);
	std::cout << "[PASS] logic: trimmed clip size estimate (ED-01b)" << std::endl;

	auto plan = plan_share_export(kDiscordLimitBytes, 30000); // 30 s into 10 MB
	PT_CHECK(plan.feasible);
	PT_CHECK(plan.video_kbps > 1500 && plan.video_kbps < 2500);
	PT_CHECK(plan.max_height == 720);
	const double total_kbits = (plan.video_kbps + plan.audio_kbps) * 30.0;
	PT_CHECK(total_kbits * 1000.0 / 8.0 <= static_cast<double>(kDiscordLimitBytes));
	plan = plan_share_export(kDiscordNitroLimitBytes, 30000); // 30 s into 50 MB -> 1080p
	PT_CHECK(plan.feasible && plan.max_height == 0 && plan.video_kbps <= 12000);
	plan = plan_share_export(kDiscordLimitBytes, 600000); // 10 min cannot fit 10 MB
	PT_CHECK(!plan.feasible);
	PT_CHECK(plan.max_duration_ms > 100000 && plan.max_duration_ms < 200000);
	plan = plan_share_export(kDiscordLimitBytes, 0);
	PT_CHECK(!plan.feasible);
	std::cout << "[PASS] logic: share export plan (L-06)" << std::endl;

	PT_CHECK(clip_base_name("Counter-Strike 2", 2026, 11, 28, 1, 2, 3) == "Counter-Strike 2 2026-11-28 01-02-03");
	PT_CHECK(sanitize_file_component("Tom Clancy's: Rainbow Six\\Siege?") == "Tom Clancy's Rainbow Six Siege");
	PT_CHECK(sanitize_file_component("  ...  ") == "Clip");
	PT_CHECK(sanitize_file_component("Game.") == "Game");
	PT_CHECK(sanitize_file_component("Wied\xC5\xBAmin 3") == "Wied\xC5\xBAmin 3"); // UTF-8 kept
	PT_CHECK(sanitize_file_component(std::string(200, 'a')).size() == 80);
	std::cout << "[PASS] logic: clip file names (L-02)" << std::endl;

	auto tr = short_clip_range(120000, 30000);
	PT_CHECK(tr.needed && tr.in_ms == 90000 && tr.out_ms == 120000);
	PT_CHECK(!short_clip_range(30500, 30000).needed); // within tolerance: keep as is
	PT_CHECK(!short_clip_range(20000, 30000).needed);
	PT_CHECK(!short_clip_range(0, 30000).needed);
	PT_CHECK(!short_clip_range(60000, 0).needed);
	std::cout << "[PASS] logic: short clip range (UX-07a)" << std::endl;

	std::string games = add_user_game("", "MyGame.EXE", "My Game");
	games = add_user_game(games, "other.exe", "");
	games = add_user_game(games, "mygame.exe", "My Game Renamed"); // replaces, no duplicate
	auto parsed = parse_user_games(games);
	PT_CHECK(parsed.size() == 2);
	PT_CHECK(parsed[0].first == "other.exe" && parsed[0].second == "other.exe");
	PT_CHECK(parsed[1].first == "mygame.exe" && parsed[1].second == "My Game Renamed");
	PT_CHECK(parse_user_games("\n\t\nx.exe\tX\r\n").size() == 1);
	std::string never = add_exe(add_exe("", "Chrome.exe"), "chrome.exe");
	PT_CHECK(parse_exe_list(never).size() == 1 && parse_exe_list(never)[0] == "chrome.exe");
	const Rect monitor{0, 0, 1920, 1080};
	PT_CHECK(covers_monitor(Rect{0, 0, 1920, 1080}, monitor));
	PT_CHECK(covers_monitor(Rect{-1, -1, 1921, 1081}, monitor)); // borderless with a tiny overhang
	PT_CHECK(!covers_monitor(Rect{0, 0, 1280, 720}, monitor));
	PT_CHECK(!covers_monitor(Rect{0, 30, 1920, 1080}, monitor)); // maximized window under a title bar
	PT_CHECK(covers_monitor(Rect{1920, 0, 4480, 1440}, Rect{1920, 0, 4480, 1440})); // second monitor
	PT_CHECK(!covers_monitor(Rect{0, 0, 100, 100}, Rect{0, 0, 0, 0}));
	std::cout << "[PASS] logic: user-marked games and never-record list (D-01a)" << std::endl;

	PT_CHECK(name_from_install_dir("C:/Games/Assassin's Creed Valhalla/") == "Assassin's Creed Valhalla");
	PT_CHECK(name_from_install_dir("D:\\Ubisoft\\Far Cry 6") == "Far Cry 6");
	PT_CHECK(name_from_install_dir("Game") == "Game");
	PT_CHECK(name_from_install_dir("").empty());
	PT_CHECK(std::string(game_source_to_string(GameSource::Gog)) == "GOG");
	PT_CHECK(battle_net_product_id(R"("C:\Program Files\Battle.net\Battle.net.exe" --mode=uninstall --uid=WoW)") == "wow");
	PT_CHECK(battle_net_product_id(R"(C:\ProgramData\Battle.net\Agent\Blizzard Uninstaller.exe "--uid=prometheus")") ==
		 "prometheus");
	PT_CHECK(battle_net_product_id(R"(C:\Apps\not-battle.net.exe --uid=wow)").empty());
	PT_CHECK(battle_net_product_id(R"(C:\Battle.net\Battle.net.exe --uid=battle.net)").empty());
	PT_CHECK(battle_net_product_id(R"(C:\Battle.net\Battle.net.exe --uid=wow.exe)").empty());
	PT_CHECK(battle_net_product_id(R"("C:\Battle.net\Battle.net.exe --uid=wow)").empty());
	PT_CHECK(package_identity_name("Example.TestGame_8wekyb3d8bbwe") == "Example.TestGame");
	PT_CHECK(package_identity_name("Example_Invalid_8wekyb3d8bbwe").empty());
	PT_CHECK(package_identity_name("Example.TestGame_ab").empty());
	std::cout << "[PASS] logic: launcher names from install folders (D-01b)" << std::endl;

	{
		const auto t = filmstrip_seek_times(8.0, 8);
		PT_CHECK(t.size() == 8);
		PT_CHECK(t.front() > 0.49 && t.front() < 0.51);
		PT_CHECK(t.back() > 7.49 && t.back() < 7.51);
		PT_CHECK(filmstrip_seek_times(0.0, 8).empty());
		PT_CHECK(filmstrip_seek_times(10.0, 0).empty());
		std::cout << "[PASS] logic: filmstrip frames from the middle of each tile (ED-03)" << std::endl;
	}

	{
		TimelineView v;
		v.reset(60000);
		PT_CHECK(!v.zoomed());
		PT_CHECK(v.ms_at(500, 1000) == 30000);
		PT_CHECK(v.x_of(30000, 1000) > 499.9 && v.x_of(30000, 1000) < 500.1);
		// Zooming keeps the time under the cursor in place.
		v.zoom_at(15000, 4.0);
		PT_CHECK(v.zoomed());
		PT_CHECK(v.span_ms == 15000);
		PT_CHECK(v.x_of(15000, 1000) > 249.0 && v.x_of(15000, 1000) < 251.0);
		// Cannot zoom past the minimum span or scroll outside the clip.
		for (int i = 0; i < 20; ++i) v.zoom_at(15000, 4.0);
		PT_CHECK(v.span_ms == TimelineView::kMinSpanMs);
		v.scroll_by(-1000000);
		PT_CHECK(v.start_ms == 0);
		v.scroll_by(1000000);
		PT_CHECK(v.end_ms() == 60000);
		// Zooming out all the way shows the whole clip again.
		for (int i = 0; i < 20; ++i) v.zoom_at(30000, 0.25);
		PT_CHECK(!v.zoomed() && v.start_ms == 0);
		// Playback pages the view.
		v.zoom_at(0, 6.0);
		v.ensure_visible(40000);
		PT_CHECK(v.start_ms <= 40000 && v.end_ms() >= 40000);
		// Short clips: the minimum span never exceeds the clip.
		TimelineView s;
		s.reset(1500);
		s.zoom_at(700, 10.0);
		PT_CHECK(s.span_ms == 1500 && !s.zoomed());
		// Ruler steps grow with the visible span.
		PT_CHECK(ruler_step_ms(60000, 1200) == 5000);
		PT_CHECK(ruler_step_ms(5000, 1200) == 1000);
		PT_CHECK(ruler_step_ms(600000, 1200) == 60000);
		std::cout << "[PASS] logic: timeline zoom and scroll (ED-01c)" << std::endl;
	}

	PT_CHECK(normalize_stored_game_name("Inne nagrania").empty());
	PT_CHECK(normalize_stored_game_name("other").empty());
	PT_CHECK(normalize_stored_game_name("Counter-Strike 2") == "Counter-Strike 2");
	PT_CHECK(game_folder_name("Tom Clancy's Rainbow Six: Siege") == "Tom Clancy's Rainbow Six Siege");
	PT_CHECK(game_folder_name("Gra?.") == "Gra");
	std::cout << "[PASS] logic: stored game names and per-game folders (L-02b)" << std::endl;

	{
		const uint64_t MB = 1024ULL * 1024ULL;
		std::vector<CleanupCandidate> clips = {
			{"new", 300 * MB, 400, false, false},
			{"old_fav", 300 * MB, 100, true, false},
			{"old", 300 * MB, 200, false, false},
			{"mid", 300 * MB, 300, false, false},
			{"gone", 900 * MB, 50, false, true},
		};
		// Off / under the limit: nothing moves.
		PT_CHECK(plan_library_cleanup(clips, 0).ids.empty());
		PT_CHECK(plan_library_cleanup(clips, 2000 * MB).ids.empty());
		PT_CHECK(plan_library_cleanup(clips, 2000 * MB).total_bytes == 1200 * MB); // missing files take no space
		// 1200 MB over a 700 MB limit: the oldest non-favorites go first, favorites stay.
		auto plan = plan_library_cleanup(clips, 700 * MB);
		PT_CHECK(plan.ids.size() == 2 && plan.ids[0] == "old" && plan.ids[1] == "mid");
		PT_CHECK(plan.freed_bytes == 600 * MB && !plan.still_over);
		// The clip just saved is never removed; favorites alone can stay over the limit.
		plan = plan_library_cleanup(clips, 100 * MB, "new");
		PT_CHECK(plan.ids.size() == 2);
		PT_CHECK(std::find(plan.ids.begin(), plan.ids.end(), "new") == plan.ids.end());
		PT_CHECK(std::find(plan.ids.begin(), plan.ids.end(), "old_fav") == plan.ids.end());
		PT_CHECK(plan.still_over);
		PT_CHECK(gigabytes_to_bytes(0) == 0 && gigabytes_to_bytes(2) == 2048 * MB);
		std::cout << "[PASS] logic: library size limit picks the oldest non-favorites (UX-07b)" << std::endl;
	}

	{
		BookmarkLog log;
		const int64_t t0 = 1'000'000;
		log.add(t0 + 10'000);  // 50 s before the save
		log.add(t0 + 52'000);  // 8 s before the save
		log.add(t0 + 70'000);  // after the save: ignored
		const int64_t save = t0 + 60'000;
		PT_CHECK(log.seconds_before_end(save, 120.0) > 7.9 && log.seconds_before_end(save, 120.0) < 8.1);
		// A 5 s clip contains no mark; a 30 s clip contains the 8 s one.
		PT_CHECK(log.seconds_before_end(save, 5.0) < 0.0);
		PT_CHECK(marker_offset_in_clip(8.0, 30.0) > 21.9 && marker_offset_in_clip(8.0, 30.0) < 22.1);
		PT_CHECK(marker_offset_in_clip(8.0, 5.0) < 0.0);
		PT_CHECK(marker_offset_in_clip(-1.0, 30.0) < 0.0);
		// Marks older than the buffer are dropped (privacy), future ones too.
		log.prune(save, 30'000);
		PT_CHECK(log.size() == 1);
		log.clear();
		PT_CHECK(log.seconds_before_end(save, 120.0) < 0.0);
		std::cout << "[PASS] logic: moment bookmarks map to a position in the clip (UX-13)" << std::endl;
	}
}

static void test_quality_preset()
{
	auto o = preset_output(QualityPreset::Standard, 2560, 1440);
	PT_CHECK(o.width == 1920 && o.height == 1080 && o.fps == 60);
	o = preset_output(QualityPreset::Light, 2560, 1440);
	PT_CHECK(o.width == 1280 && o.height == 720 && o.fps == 30);
	o = preset_output(QualityPreset::Light, 1024, 576);
	PT_CHECK(o.width == 1024 && o.height == 576 && o.fps == 30);
	o = preset_output(QualityPreset::High, 2560, 1440);
	PT_CHECK(o.width == 2560 && o.height == 1440 && o.fps == 60);
	o = preset_output(QualityPreset::Standard, 3440, 1440); // ultrawide keeps aspect
	PT_CHECK(o.height == 1080 && o.width == 2580);
	o = preset_output(QualityPreset::Standard, 1366, 768); // smaller than 1080p stays native
	PT_CHECK(o.width == 1366 && o.height == 768);
	o = preset_output(QualityPreset::Standard, 0, 0);
	PT_CHECK(o.width == 1920 && o.height == 1080);
	std::cout << "[PASS] logic: first-run quality presets (UX-02)" << std::endl;
}

static void test_studio_source()
{
	// ST-01: the quick "Tekst" tile passes text_gdiplus_v2, all registered ids work.
	PT_CHECK(is_text_source_id("text_gdiplus"));
	PT_CHECK(is_text_source_id("text_gdiplus_v2"));
	PT_CHECK(is_text_source_id("text_gdiplus_v3"));
	PT_CHECK(!is_text_source_id("image_source"));
	PT_CHECK(!is_text_source_id(""));

	// ST-01: confirming the same name (or only whitespace) must not save the scene.
	PT_CHECK(!source_rename_is_change("Gra", "Gra"));
	PT_CHECK(!source_rename_is_change("Gra", "  Gra\t"));
	PT_CHECK(!source_rename_is_change("Gra", "   "));
	PT_CHECK(source_rename_is_change("Gra", "Gameplay"));
	PT_CHECK(source_rename_is_change("Gra", " Gra 2 "));
	PT_CHECK(trim_source_name("  Gra 2 \r\n") == "Gra 2");
	PT_CHECK(trim_source_name("\t \n").empty());
	std::cout << "[PASS] logic: studio text tiles and unchanged rename (ST-01)" << std::endl;
}

static void test_library_selection()
{
	std::vector<LibrarySelectionEntry> entries;
	for (int i = 0; i < 300; ++i) {
		LibrarySelectionEntry e;
		e.id = "clip_" + std::to_string(i);
		e.size_bytes = 1000 + static_cast<uint64_t>(i);
		e.file_exists = i % 30 != 0;              // 10 missing
		e.recycle_bin_accepts = i > 5;            // 5 existing clips cannot be recycled
		entries.push_back(e);
	}
	const auto plan = plan_library_bulk_delete(entries);
	PT_CHECK(plan.deletable_ids.size() == 285);
	PT_CHECK(plan.missing_ids.size() == 10);
	PT_CHECK(plan.not_recyclable_ids.size() == 5);
	PT_CHECK(plan.deletable_ids.front() == "clip_6");
	PT_CHECK(plan.deletable_ids.back() == "clip_299");
	uint64_t expected_bytes = 0;
	for (const auto &entry : entries) {
		if (entry.file_exists && entry.recycle_bin_accepts) {
			expected_bytes += entry.size_bytes;
		}
	}
	PT_CHECK(plan.bytes_freed == expected_bytes);
	PT_CHECK(!plan.empty());

	PT_CHECK(plan_library_bulk_delete({}).empty());
	PT_CHECK(!bulk_favorite_target({})); // empty selection is handled by the UI, target is harmless
	PT_CHECK(bulk_favorite_target({false, true}));
	PT_CHECK(!bulk_favorite_target({true, true}));
	std::cout << "[PASS] logic: bulk library delete plan and favorite target (UX-27)" << std::endl;
}

static void test_export_recovery()
{
	ExportFailureContext ctx;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::ProcessError);

	ctx.source_exists = false;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::SourceMissing);
	PT_CHECK(export_failure_is_retryable(ExportFailureKind::SourceMissing));

	ctx = {};
	ctx.source_readable = false;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::SourceUnreadable);
	PT_CHECK(export_failure_is_retryable(ExportFailureKind::SourceUnreadable));

	ctx = {};
	ctx.range_valid = false;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::InvalidRange);
	PT_CHECK(!export_failure_is_retryable(ExportFailureKind::InvalidRange));

	ctx = {};
	ctx.destination_writable = false;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::DestinationUnwritable);
	PT_CHECK(export_failure_is_retryable(ExportFailureKind::DestinationUnwritable));

	ctx = {};
	ctx.required_bytes = 1000;
	ctx.available_bytes = 999;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::DiskFull);
	ctx.available_bytes = 1000;
	PT_CHECK(classify_export_failure(ctx) != ExportFailureKind::DiskFull);

	ctx = {};
	ctx.encoder_available = false;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::EncoderUnavailable);
	PT_CHECK(export_failure_needs_software_fallback(ExportFailureKind::EncoderUnavailable));

	PT_CHECK(export_failure_from_stderr("No space left on device") == ExportFailureKind::DiskFull);
	PT_CHECK(export_failure_from_stderr("Permission denied") == ExportFailureKind::DestinationUnwritable);
	PT_CHECK(export_failure_from_stderr("Unknown encoder 'h264_nvenc'") ==
		 ExportFailureKind::EncoderUnavailable);
	PT_CHECK(export_failure_from_stderr("could not open input") == ExportFailureKind::SourceUnreadable);
	PT_CHECK(export_failure_from_stderr("[h264_nvenc] Cannot load nvcuda.dll") ==
		 ExportFailureKind::EncoderUnavailable);
	PT_CHECK(export_failure_from_stderr("Could not open encoder before EOF") ==
		 ExportFailureKind::EncoderUnavailable);
	PT_CHECK(export_failure_from_stderr("No space left on device\nCould not open encoder before EOF") ==
		 ExportFailureKind::DiskFull);
	PT_CHECK(export_failure_from_stderr("some random error") == ExportFailureKind::None);

	ctx = {};
	ctx.output_empty = true;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::EmptyOutput);

	ctx = {};
	ctx.cancelled = true;
	PT_CHECK(classify_export_failure(ctx) == ExportFailureKind::Cancelled);
	PT_CHECK(!export_failure_is_retryable(ExportFailureKind::Cancelled));

	// 60 s at 12 Mbps + 192 kbps ≈ 91 MB, plus 10% and 8 MB headroom.
	const uint64_t encoded = export_required_bytes(0, 60000, 0, 60000, 12000, 192, false);
	PT_CHECK(encoded > 90ULL * 1024 * 1024 && encoded < 110ULL * 1024 * 1024);
	const uint64_t copy = export_required_bytes(1000, 10000, 0, 5000, 0, 0, true);
	PT_CHECK(copy >= 8ULL * 1024 * 1024 + 500 && copy < 8ULL * 1024 * 1024 + 700);

	uint64_t over_by = 0;
	PT_CHECK(check_export_size(100, 100, &over_by) == ExportSizeStatus::Ok);
	PT_CHECK(over_by == 0);
	PT_CHECK(check_export_size(101, 100, &over_by) == ExportSizeStatus::TooLarge);
	PT_CHECK(over_by == 1);
	PT_CHECK(check_export_size(0, 100, &over_by) == ExportSizeStatus::Empty);
	PT_CHECK(check_export_size(999, 0, &over_by) == ExportSizeStatus::Ok);
	PT_CHECK(!export_failure_is_retryable(ExportFailureKind::SizeLimitExceeded));
	std::cout << "[PASS] logic: export failure classification, retry rules and size limits (UX-26/REL-11)"
		  << std::endl;
}

static void test_ui_tour_fixture()
{
	// UI-02: the tour library needs 8-12 clips, 2-3 games, one favorite and one Smart Clip.
	const auto clips = tour_sample_clips();
	PT_CHECK(clips.size() >= 8 && clips.size() <= 12);
	std::set<std::string> games;
	int favorites = 0, smart = 0, today = 0, yesterday = 0;
	for (const auto &c : clips) {
		games.insert(c.game_name);
		favorites += c.favorite ? 1 : 0;
		smart += c.smart ? 1 : 0;
		today += c.age_sec < 6 * 3600 ? 1 : 0;
		yesterday += c.age_sec >= 24 * 3600 && c.age_sec < 48 * 3600 ? 1 : 0;
		PT_CHECK(c.duration_sec > 0 && c.duration_sec <= 120);
		PT_CHECK(c.game_name.empty() == c.game_exe.empty());
	}
	PT_CHECK(games.size() >= 2 && games.size() <= 4);
	PT_CHECK(games.count("") == 1); // "Other recordings"
	PT_CHECK(favorites == 1);
	PT_CHECK(smart == 1);
	PT_CHECK(today >= 2 && yesterday >= 2);

	const auto args = tour_sample_ffmpeg_args(clips[0], "C:/t/out.mp4");
	PT_CHECK(args.back() == "C:/t/out.mp4");
	PT_CHECK(std::find(args.begin(), args.end(), "testsrc2=size=1280x720:rate=30:duration=45") != args.end());
	// QP-09: tour sample audio is silence — playing a sample in the tour must never beep.
	PT_CHECK(std::find(args.begin(), args.end(), "anullsrc=channel_layout=stereo:sample_rate=48000") != args.end());
	PT_CHECK(std::none_of(args.begin(), args.end(), [](const std::string &a) { return a.rfind("sine=", 0) == 0; }));
	PT_CHECK(std::find(args.begin(), args.end(), "-y") != args.end());

	PT_CHECK(tour_sample_file_stem(clips[0], 2026, 12, 3, 9, 5, 7) == "Counter-Strike 2 2026-12-03 09-05-07");
	PT_CHECK(tour_sample_file_stem(clips[5], 2026, 1, 1, 0, 0, 0) == "Replay 2026-01-01 00-00-00");

	PT_CHECK(html_escape("a<b>&\"'") == "a&lt;b&gt;&amp;&quot;&#39;");
	const std::string html = tour_gallery_html({"1920x1080_02_clips.png", "1280x720_02_clips.png",
						    "1280x720_01_games.png", "toast.png", "dialog_<x>.png",
						    "window_geometry.txt", "99999999x1_01_bad.png"});
	// Steps in order, sizes side by side with the smaller first, others after, text files ignored.
	const auto games_pos = html.find("<h2>01_games</h2>");
	const auto clips_pos = html.find("<h2>02_clips</h2>");
	PT_CHECK(games_pos != std::string::npos && clips_pos != std::string::npos && games_pos < clips_pos);
	PT_CHECK(html.find("1280x720_02_clips.png", clips_pos) < html.find("1920x1080_02_clips.png", clips_pos));
	PT_CHECK(html.find("toast.png") > clips_pos);
	PT_CHECK(html.find("dialog_&lt;x&gt;.png") != std::string::npos);
	PT_CHECK(html.find("dialog_<x>") == std::string::npos);
	PT_CHECK(html.find("window_geometry") == std::string::npos);
	PT_CHECK(html.find("99999999x1_01_bad.png") != std::string::npos); // listed as "other", no crash
	PT_CHECK(tour_gallery_html({}).find("<body>") != std::string::npos);
	std::cout << "[PASS] logic: UI tour sample clips and gallery (UI-02)" << std::endl;
}

static void test_disk_space_estimate()
{
	PT_CHECK(codec_from_encoder_id("amd_av1") == VideoCodec::AV1);
	PT_CHECK(codec_from_encoder_id("obs_nvenc_hevc_tex") == VideoCodec::HEVC);
	PT_CHECK(codec_from_encoder_id("h265_texture_amf") == VideoCodec::HEVC);
	PT_CHECK(codec_from_encoder_id("x264") == VideoCodec::H264);

	// Constant bitrate is used as is; constant quality uses the table + 25%.
	PT_CHECK(estimate_replay_bitrate_kbps(20000, 1920, 1080, 60, VideoCodec::AV1) == 20320);
	PT_CHECK(estimate_replay_bitrate_kbps(0, 1920, 1080, 60, VideoCodec::AV1) == 15320);

	// bitrate x length x 3
	PT_CHECK(estimate_required_disk_bytes(20000, 60) == 20000ULL * 1000 / 8 * 60 * 3);
	// No 32-bit overflow on long buffers at high bitrates.
	PT_CHECK(estimate_required_disk_bytes(160000, 1200) == 72000000000ULL);
	// Never below the free space a save requires.
	PT_CHECK(estimate_required_disk_bytes(2000, 15) == kMinReplayFreeBytes);
	PT_CHECK(estimate_required_disk_bytes(0, 0) == kMinReplayFreeBytes);
	std::cout << "[PASS] logic: disk space estimate for a game session (R-08)" << std::endl;
}

static void test_data_dir()
{
	namespace fs = std::filesystem;
	const fs::path root = fs::temp_directory_path() / "playtape_logic_data_dir";
	const fs::path appdata = "roaming";
	const fs::path portable = root / "config" / "PlayTape";
	const fs::path installed = appdata / "PlayTape";
	fs::remove_all(root);
	fs::create_directories(root);

	PT_CHECK(data_dir({L"PlayTape.exe"}, root, appdata) == installed);
	PT_CHECK(data_dir({L"PlayTape.exe", L"--portable"}, root, appdata) == portable);
	PT_CHECK(data_dir({L"PlayTape.exe", L"-p"}, root, appdata) == portable);
	PT_CHECK(data_dir({L"PlayTape.exe", L"--portable-x"}, root, appdata) == installed);
	PT_CHECK(data_dir({L"PlayTape.exe"}, root, {}) == portable);

	std::ofstream(root / "portable_mode.txt").put('1');
	PT_CHECK(data_dir({L"PlayTape.exe"}, root, appdata) == portable);
	fs::remove_all(root);
	std::cout << "[PASS] logic: portable launches keep data in the install root (DEV-08)" << std::endl;
}

int main()
{
	test_data_dir();
	test_disk_space_estimate();
	test_vdf_parser();
	test_version_compare();
	test_window_string();
	test_recording_math();
	test_resolution_choice();
	test_editor_key_steps();
	test_editor_key_playback();
	test_editor_key_exit();
	test_auto_fit_trigger();
	test_capture_lost_debounce();
	test_aspect_fit();
	test_game_identity_and_session();
	test_highlight_rules();
	test_capture_source_plan();
	test_audio_channels();
	test_audio_rules();
	test_encoder_selection();
	test_replay_status();
	test_capture_deck_states();
	test_capture_deck_geometry();
	test_obs_video_settings();
	test_grid_layout();
	test_clock_text_and_zoom_level();
	test_session_summary();
	test_quality_preset();
	test_studio_source();
	test_export_recovery();
	test_library_selection();
	test_ui_tour_fixture();
	test_ui_tour_design_clips();
	test_bookmark_ages();
	run_parser_tests();
	const int failures = playtape::tests::pt_failures();
	std::cout << "playtape-logic tests: " << failures << " failures" << std::endl;
	return failures == 0 ? 0 : 1;
}
