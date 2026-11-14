#include "recording_profile.hpp"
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

namespace {

struct CanonicalPoint {
	uint32_t width;
	uint32_t height;
	uint32_t fps;
	uint32_t av1_kbps;
	uint32_t hevc_kbps;
	uint32_t h264_kbps;
};

// Canonical 36-entry reference matrix
static const CanonicalPoint s_canonical_table[12] = {
	{1280, 720,  30,  4000,  5000,  6000},
	{1280, 720,  60,  6000,  7500,  9000},
	{1280, 720, 120,  9000, 11250, 13500},

	{1920, 1080,  30,  8000, 10000, 12000},
	{1920, 1080,  60, 12000, 15000, 18000},
	{1920, 1080, 120, 18000, 22500, 27000},

	{2560, 1440,  30, 16000, 20000, 24000},
	{2560, 1440,  60, 24000, 30000, 36000},
	{2560, 1440, 120, 36000, 45000, 54000},

	{3840, 2160,  30, 32000, 40000, 48000},
	{3840, 2160,  60, 48000, 60000, 72000},
	{3840, 2160, 120, 72000, 90000, 108000},
};

uint32_t get_canonical_bitrate(const CanonicalPoint &cp, VideoCodec codec)
{
	switch (codec) {
	case VideoCodec::AV1: return cp.av1_kbps;
	case VideoCodec::HEVC: return cp.hevc_kbps;
	case VideoCodec::H264: return cp.h264_kbps;
	default: return cp.av1_kbps;
	}
}

} // namespace

uint32_t RecordingProfileService::calculate_cbr_bitrate_kbps(uint32_t width, uint32_t height, uint32_t fps, VideoCodec codec)
{
	if (width == 0 || height == 0) {
		width = 1920;
		height = 1080;
	}
	if (fps == 0) {
		fps = 60;
	}

	// 1. Check exact canonical match
	for (const auto &cp : s_canonical_table) {
		if (cp.width == width && cp.height == height && cp.fps == fps) {
			return get_canonical_bitrate(cp, codec);
		}
	}

	// 2. Base reference tiers at 60 FPS
	// Tier 0: 720p60 (921,600 px)
	// Tier 1: 1080p60 (2,073,600 px)
	// Tier 2: 1440p60 (3,686,400 px)
	// Tier 3: 2160p60 (8,294,400 px)
	const double p_tiers[4] = {
		1280.0 * 720.0,
		1920.0 * 1080.0,
		2560.0 * 1440.0,
		3840.0 * 2160.0
	};

	double b60_tiers[4];
	for (int i = 0; i < 4; ++i) {
		// Index 1, 4, 7, 10 are the 60 FPS entries in s_canonical_table
		b60_tiers[i] = static_cast<double>(get_canonical_bitrate(s_canonical_table[i * 3 + 1], codec));
	}

	double p = static_cast<double>(width) * static_cast<double>(height);
	double b60 = 0.0;

	if (p <= p_tiers[0]) {
		// Scale down from 720p with sub-linear power law
		double ratio = p / p_tiers[0];
		b60 = b60_tiers[0] * std::pow(std::max(0.2, ratio), 0.85);
	} else if (p >= p_tiers[3]) {
		// Scale up from 2160p
		double ratio = p / p_tiers[3];
		b60 = b60_tiers[3] * std::pow(ratio, 0.85);
	} else {
		// Log-linear interpolation between enclosing tiers
		for (int i = 0; i < 3; ++i) {
			if (p >= p_tiers[i] && p <= p_tiers[i + 1]) {
				double t = std::log(p / p_tiers[i]) / std::log(p_tiers[i + 1] / p_tiers[i]);
				b60 = b60_tiers[i] * std::exp(t * std::log(b60_tiers[i + 1] / b60_tiers[i]));
				break;
			}
		}
	}

	// 3. FPS scaling
	// Exact table ratios: 30 FPS is 2/3 (0.6667x), 60 FPS is 1.0x, 120 FPS is 1.5x
	// Exponent alpha = ln(1.5) / ln(2.0) = 0.5849625
	double fps_factor = 1.0;
	if (fps == 30) {
		fps_factor = 2.0 / 3.0;
	} else if (fps == 60) {
		fps_factor = 1.0;
	} else if (fps == 120) {
		fps_factor = 1.5;
	} else {
		fps_factor = std::pow(static_cast<double>(fps) / 60.0, 0.58496250072);
	}

	double final_bitrate = b60 * fps_factor;

	// Clamp to reasonable boundaries [2000, 160000] kbps
	final_bitrate = std::clamp(final_bitrate, 2000.0, 160000.0);

	// Round to nearest 250 kbps for clean user display
	uint32_t rounded = static_cast<uint32_t>(std::round(final_bitrate / 250.0) * 250.0);
	return rounded;
}

uint32_t RecordingProfileService::calculate_recommended_replay_memory_mb(
	uint32_t duration_sec, uint32_t bitrate_kbps, RateControlMode rc,
	uint32_t width, uint32_t height, uint32_t fps, VideoCodec codec)
{
	uint32_t effective_bitrate = bitrate_kbps;

	// In CQP mode, estimate equivalent bitstream rate based on canonical table + 25% peak motion headroom
	if (rc == RateControlMode::CQP || effective_bitrate == 0) {
		uint32_t table_rate = calculate_cbr_bitrate_kbps(width, height, fps, codec);
		effective_bitrate = static_cast<uint32_t>(table_rate * 1.25);
	}

	// Add audio overhead (320 kbps for high quality AAC / multitrack)
	const uint32_t audio_bitrate_kbps = 320;
	uint32_t total_bitrate_kbps = effective_bitrate + audio_bitrate_kbps;

	// Buffer MB = (duration_seconds * total_bitrate_kbps) / (8 * 1024)
	double raw_mb = (static_cast<double>(duration_sec) * total_bitrate_kbps) / 8192.0;

	// Add 25% safety headroom for container framing, keyframe spikes, and muxing buffers
	double safe_mb = raw_mb * 1.25;

	// Bound to minimum 256 MB and maximum 8192 MB (8 GB)
	uint32_t mem_mb = static_cast<uint32_t>(std::ceil(safe_mb));
	return std::clamp<uint32_t>(mem_mb, 256, 8192);
}

std::pair<uint32_t, uint32_t> RecordingProfileService::downscale_preserving_aspect(
	uint32_t base_w, uint32_t base_h, uint32_t target_h)
{
	if (base_w == 0 || base_h == 0) {
		return {1920, 1080};
	}

	// Never upscale: if target_h is greater or equal to base_h, keep base dimensions
	if (target_h >= base_h) {
		return {make_even(base_w), make_even(base_h)};
	}

	double aspect = static_cast<double>(base_w) / static_cast<double>(base_h);
	uint32_t out_h = target_h;
	uint32_t out_w = static_cast<uint32_t>(std::round(out_h * aspect));

	// Never allow output width to exceed base width
	if (out_w > base_w) {
		out_w = base_w;
	}

	return {make_even(out_w), make_even(out_h)};
}

bool RecordingProfileService::is_ultrawide(uint32_t width, uint32_t height)
{
	if (height == 0) return false;
	double aspect = static_cast<double>(width) / static_cast<double>(height);
	return aspect > 1.85; // Standard 16:9 is 1.7777...
}

std::vector<std::pair<uint32_t, uint32_t>> RecordingProfileService::get_standard_resolutions(
	uint32_t base_width, uint32_t base_height)
{
	std::vector<std::pair<uint32_t, uint32_t>> results;
	if (base_width == 0 || base_height == 0) {
		base_width = 1920;
		base_height = 1080;
	}

	// 1. Always include native as the first option
	results.push_back({make_even(base_width), make_even(base_height)});

	// Standard target heights to check downscaling for: 2160, 1440, 1080, 720
	const uint32_t target_heights[] = {2160, 1440, 1080, 720};
	for (uint32_t th : target_heights) {
		if (th < base_height) {
			auto scaled = downscale_preserving_aspect(base_width, base_height, th);
			bool exists = false;
			for (const auto &r : results) {
				if (r.first == scaled.first && r.second == scaled.second) {
					exists = true;
					break;
				}
			}
			if (!exists) {
				results.push_back(scaled);
			}
		}
	}

	return results;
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
			          (di.is_primary ? "Główny" : "Dodatkowy");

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
		fallback.name = "Monitor 1 — 1920x1080 · 60 Hz · Główny";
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
	fallback.name = "Monitor 1 (Domyślny)";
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
	s.codec = VideoCodec::AV1;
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
		s.encoder_id = "amd_av1";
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
