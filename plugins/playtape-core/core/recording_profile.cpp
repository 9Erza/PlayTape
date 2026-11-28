#include "recording_profile.hpp"
#include "core_text.hpp"
#include "encoder_manager.hpp"
#include "logger.hpp"

#include <cmath>
#include <algorithm>
#include <filesystem>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace playtape::core {

// T-02b: the math lives in playtape-logic (logic/src/recording_math.cpp).
uint32_t RecordingProfileService::calculate_cbr_bitrate_kbps(uint32_t width, uint32_t height, uint32_t fps, VideoCodec codec)
{
	return logic::calculate_cbr_bitrate_kbps(width, height, fps, codec);
}

uint32_t RecordingProfileService::calculate_recommended_replay_memory_mb(uint32_t duration_sec, uint32_t bitrate_kbps,
								       RateControlMode rc, uint32_t width, uint32_t height,
								       uint32_t fps, VideoCodec codec)
{
	return logic::calculate_recommended_replay_memory_mb(duration_sec, bitrate_kbps, rc, width, height, fps, codec);
}

std::pair<uint32_t, uint32_t> RecordingProfileService::downscale_preserving_aspect(uint32_t base_w, uint32_t base_h,
										 uint32_t target_h)
{
	return logic::downscale_preserving_aspect(base_w, base_h, target_h);
}

bool RecordingProfileService::is_ultrawide(uint32_t width, uint32_t height)
{
	return logic::is_ultrawide(width, height);
}

std::vector<std::pair<uint32_t, uint32_t>> RecordingProfileService::get_standard_resolutions(uint32_t base_width,
										       uint32_t base_height)
{
	return logic::get_standard_resolutions(base_width, base_height);
}

std::vector<DisplayInfo> RecordingProfileService::detect_displays()
{
	std::vector<DisplayInfo> displays;

#ifdef _WIN32
	struct EnumContext {
		std::vector<DisplayInfo> *list;
		int index;
	} ctx = {&displays, 0};

	auto monitor_enum_proc = [](HMONITOR hMon, HDC, LPRECT, LPARAM dwData) -> BOOL {
		auto *c = reinterpret_cast<EnumContext *>(dwData);
		MONITORINFOEXW mi;
		mi.cbSize = sizeof(mi);
		if (GetMonitorInfoW(hMon, &mi)) {
			DisplayInfo di;
			di.id = c->index++;
			di.width = static_cast<uint32_t>(mi.rcMonitor.right - mi.rcMonitor.left);
			di.height = static_cast<uint32_t>(mi.rcMonitor.bottom - mi.rcMonitor.top);
			di.is_primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;

			DEVMODEW dm;
			dm.dmSize = sizeof(dm);
			if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) {
				di.refresh_rate = dm.dmDisplayFrequency;
				if (di.refresh_rate == 0) di.refresh_rate = 60;
			} else {
				di.refresh_rate = 60;
			}

			char name[128] = {0};
			WideCharToMultiByte(CP_UTF8, 0, mi.szDevice, -1, name, sizeof(name) - 1, nullptr, nullptr);
			di.device_id = name;

			// Retrieve monitor DPI scaling
			di.dpi_scale = 1.0;
			HMODULE shcore = LoadLibraryW(L"shcore.dll");
			if (shcore) {
				typedef HRESULT(WINAPI *GetDpiForMonitorFn)(HMONITOR, int, UINT *, UINT *);
				auto fn = reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(shcore, "GetDpiForMonitor"));
				if (fn) {
					UINT dpiX = 96, dpiY = 96;
					if (SUCCEEDED(fn(hMon, 0, &dpiX, &dpiY)) && dpiX > 0) {
						di.dpi_scale = static_cast<double>(dpiX) / 96.0;
					}
				}
				FreeLibrary(shcore);
			}

			di.name = std::string("Monitor ") + std::to_string(di.id + 1) + " — " +
			          std::to_string(di.width) + "x" + std::to_string(di.height) + " · " +
			          std::to_string(di.refresh_rate) + " Hz · " +
			          (di.is_primary ? core_text("PlayTape.Display.Primary", "Główny") : core_text("PlayTape.Display.Secondary", "Dodatkowy"));

			c->list->push_back(di);
		}
		return TRUE;
	};

	EnumDisplayMonitors(nullptr, nullptr, monitor_enum_proc, reinterpret_cast<LPARAM>(&ctx));
#endif

	if (displays.empty()) {
		DisplayInfo fallback;
		fallback.id = 0;
		fallback.device_id = "\\\\.\\DISPLAY1";
		fallback.name = core_text("PlayTape.Display.FallbackPrimary", "Monitor 1 — 1920x1080 · 60 Hz · Główny");
		fallback.width = 1920;
		fallback.height = 1080;
		fallback.refresh_rate = 60;
		fallback.is_primary = true;
		fallback.dpi_scale = 1.0;
		fallback.height = 1080;
		fallback.refresh_rate = 60;
		fallback.is_primary = true;
		displays.push_back(fallback);
	}

	return displays;
}

int RecordingProfileService::get_primary_display_index()
{
	auto displays = detect_displays();
	for (size_t i = 0; i < displays.size(); ++i) {
		if (displays[i].is_primary) {
			return static_cast<int>(i);
		}
	}
	return 0;
}

DisplayInfo RecordingProfileService::get_primary_display()
{
	auto displays = detect_displays();
	for (const auto &d : displays) {
		if (d.is_primary) {
			return d;
		}
	}
	if (!displays.empty()) {
		return displays.front();
	}
	DisplayInfo fallback;
	fallback.width = 1920;
	fallback.height = 1080;
	fallback.is_primary = true;
	fallback.name = core_text("PlayTape.Display.FallbackDefault", "Monitor 1 (Domyślny)");
	return fallback;
}

RecordingSettings RecordingProfileService::get_recommended_settings()
{
	RecordingSettings s;
	DisplayInfo primary = get_primary_display();

	s.monitor_id = primary.id;
	s.base_width = primary.width;
	s.base_height = primary.height;

	// P0-5: Native display resolution as default (AUTO / NATIVE MODE)
	// Output resolution matches native resolution of selected screen (e.g. 2560x1440 for 1440p, 1920x1080 for 1080p)
	s.output_width = primary.width;
	s.output_height = primary.height;

	s.fps = 60;
	s.codec = VideoCodec::H264; // DEC-1: default H.264 for maximum player compatibility
	s.rate_control = RateControlMode::CQP;
	s.quality_cqp = 22;
	s.target_bitrate_kbps = calculate_cbr_bitrate_kbps(s.output_width, s.output_height, s.fps, s.codec);
	s.keyframe_interval_sec = 2;
	s.preset = EncoderPreset::Quality;
	s.replay_duration_sec = 60;
	s.replay_memory_mb = calculate_recommended_replay_memory_mb(
		s.replay_duration_sec, s.target_bitrate_kbps, s.rate_control,
		s.output_width, s.output_height, s.fps, s.codec);

	// Select best functional encoder
	auto best = EncoderManager::instance().best_recommended_encoder();
	if (best) {
		s.encoder_id = best->simple_name;
	} else {
		s.encoder_id = "x264";
	}

	return s;
}

bool RecordingProfileService::apply_settings_to_obs(const RecordingSettings &settings)
{
	EncoderProfileOptions options;
	options.base_width = make_even(settings.base_width);
	options.base_height = make_even(settings.base_height);
	options.output_width = make_even(settings.output_width);
	options.output_height = make_even(settings.output_height);
	options.fps = settings.fps;
	options.recording_format = "hybrid_mp4";
	options.recording_quality = (settings.rate_control == RateControlMode::CBR) ? "Stream" : "HQ";
	options.encoder_simple_id = settings.encoder_id;
	options.replay_buffer_seconds = settings.replay_duration_sec;
	options.replay_buffer_max_mb = settings.replay_memory_mb;
	options.output_path = settings.output_path;

	// In OBS profile directory
	std::string profile_dir = "config/obs-studio/basic/profiles/PlayTape-Default";
	char *app_data = nullptr;
#ifdef _WIN32
	size_t len = 0;
	if (_dupenv_s(&app_data, &len, "APPDATA") == 0 && app_data) {
		profile_dir = std::string(app_data) + "/PlayTape/basic/profiles/PlayTape-Default";
		free(app_data);
	}
#endif

	return EncoderManager::write_profile_ini(profile_dir, "PlayTape-Default", options, true);
}

} // namespace playtape::core
