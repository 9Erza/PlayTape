#include "encoder_manager.hpp"
#include "path_utils.hpp"
#include "logger.hpp"
#include "playtape/logic/encoder_selection.hpp"
#include <obs.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <filesystem>
#include <fstream>
#include <algorithm>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi.h>

using playtape::core::to_path;
using playtape::core::to_utf8;
#endif

namespace fs = std::filesystem;

namespace playtape {

EncoderManager &EncoderManager::instance()
{
	static EncoderManager s_instance;
	return s_instance;
}

EncoderManager::EncoderManager()
{
}

void EncoderManager::ensure_detected() const
{
	if (!detected_) {
		// The singleton is never a const object, so this is well-defined.
		const_cast<EncoderManager *>(this)->detect_encoders();
	}
}

void EncoderManager::detect_encoders()
{
	encoders_.clear();

	std::vector<HardwareEncoder> candidates = {
		// AV1 Hardware
		{"amd_av1", "av1_texture_amf", "AMD AMF AV1", GpuVendor::AMD, true, false, true, false, false},
		{"nvenc_av1", "jim_av1_nvenc", "NVIDIA NVENC AV1", GpuVendor::NVIDIA, true, false, true, false, false},
		{"nvenc_av1", "ffmpeg_av1_nvenc", "NVIDIA NVENC AV1 (FFmpeg)", GpuVendor::NVIDIA, true, false, true, false, false},
		{"qsv_av1", "obs_qsv11_av1", "Intel QuickSync AV1", GpuVendor::Intel, true, false, true, false, false},

		// HEVC Hardware
		{"amd_hevc", "h265_texture_amf", "AMD AMF HEVC", GpuVendor::AMD, false, true, true, false, false},
		{"nvenc_hevc", "jim_hevc_nvenc", "NVIDIA NVENC HEVC", GpuVendor::NVIDIA, false, true, true, false, false},
		{"nvenc_hevc", "ffmpeg_hevc_nvenc", "NVIDIA NVENC HEVC (FFmpeg)", GpuVendor::NVIDIA, false, true, true, false, false},
		{"qsv_hevc", "obs_qsv11_hevc", "Intel QuickSync HEVC", GpuVendor::Intel, false, true, true, false, false},

		// H.264 Hardware
		{"amd", "h264_texture_amf", "AMD AMF H.264", GpuVendor::AMD, false, false, true, false, false},
		{"nvenc", "ffmpeg_nvenc", "NVIDIA NVENC H.264", GpuVendor::NVIDIA, false, false, true, false, false},
		{"qsv", "obs_qsv11", "Intel QuickSync H.264", GpuVendor::Intel, false, false, true, false, false},

		// Fallback Software
		{"x264", "obs_x264", "Software (x264)", GpuVendor::Unknown, false, false, false, false, false}
	};

	if (!obs_initialized()) {
		for (auto &cand : candidates) {
			cand.is_registered = true;
			cand.is_functional = true;
			encoders_.push_back(cand);
		}
		detected_ = true;
		return;
	}

	size_t idx = 0;
	const char *id = nullptr;
	std::vector<std::string> registered_ids;

	while (obs_enum_encoder_types(idx++, &id)) {
		if (id) {
			registered_ids.push_back(id);
		}
	}

	for (auto &cand : candidates) {
		for (const auto &reg_id : registered_ids) {
			if (cand.obs_encoder_id == reg_id) {
				cand.is_registered = true;
				cand.is_functional = probe_encoder_functional(cand.obs_encoder_id);
				encoders_.push_back(cand);
				Logger::info("Detected video encoder: " + cand.display_name + " (" + cand.obs_encoder_id +
					     ") [registered=" + (cand.is_registered ? "true" : "false") +
					     ", functional=" + (cand.is_functional ? "true" : "false") + "]");
				break;
			}
		}
	}

	if (registered_ids.empty()) {
		// Encoder modules are not loaded yet: do not cache an empty list (E-04).
		Logger::warning("EncoderManager: no encoder types registered yet, detection postponed");
		return;
	}

	// Always ensure x264 fallback exists if registered
	if (encoders_.empty()) {
		for (const auto &cand : candidates) {
			if (cand.simple_name == "x264") {
				auto fallback = cand;
				fallback.is_registered = true;
				fallback.is_functional = true;
				encoders_.push_back(fallback);
				break;
			}
		}
	}

	detected_ = true;
}

bool EncoderManager::probe_encoder_functional(const std::string &obs_encoder_id)
{
	if (!obs_initialized()) {
		// In unit test runner without libobs video context
		return true;
	}

	// Create a temporary probe instance of the encoder
	obs_encoder_t *enc = obs_video_encoder_create(obs_encoder_id.c_str(), "playtape_probe_enc", nullptr, nullptr);
	if (enc) {
		obs_encoder_release(enc);
		return true;
	}
	return false;
}

std::optional<HardwareEncoder> EncoderManager::best_recommended_encoder() const
{
	ensure_detected();
	// 1. Try functional Hardware H.264 (DEC-1: default codec for compatibility)
	for (const auto &enc : encoders_) {
		if (enc.is_hardware && !enc.is_av1 && !enc.is_hevc && enc.is_functional) {
			return enc;
		}
	}
	// 2. Try functional Hardware HEVC
	for (const auto &enc : encoders_) {
		if (enc.is_hardware && enc.is_hevc && enc.is_functional) {
			return enc;
		}
	}
	// 3. Try functional Hardware AV1
	for (const auto &enc : encoders_) {
		if (enc.is_hardware && enc.is_av1 && enc.is_functional) {
			return enc;
		}
	}
	// 4. Fallback
	for (const auto &enc : encoders_) {
		if (enc.is_functional) {
			return enc;
		}
	}
	if (!encoders_.empty()) {
		return encoders_.front();
	}
	return std::nullopt;
}

std::optional<HardwareEncoder> EncoderManager::find_best_for_codec(const std::string &codec) const
{
	ensure_detected();
	if (codec == "av1") {
		for (const auto &enc : encoders_) {
			if (enc.is_hardware && enc.is_av1 && enc.is_functional) return enc;
		}
	} else if (codec == "hevc" || codec == "h265") {
		for (const auto &enc : encoders_) {
			if (enc.is_hardware && enc.is_hevc && enc.is_functional) return enc;
		}
	} else if (codec == "h264" || codec == "avc") {
		for (const auto &enc : encoders_) {
			if (enc.is_hardware && !enc.is_av1 && !enc.is_hevc && enc.is_functional) return enc;
		}
	}

	// If requested hardware codec is not available, check for exact match by simple_name
	for (const auto &enc : encoders_) {
		if (enc.simple_name == codec && enc.is_functional) return enc;
	}

	// Fallback to best recommended
	return best_recommended_encoder();
}

std::optional<HardwareEncoder> EncoderManager::find_encoder(const std::string &simple_name) const
{
	ensure_detected();
	for (const auto &enc : encoders_) {
		if (enc.simple_name == simple_name) {
			return enc;
		}
	}
	return std::nullopt;
}

std::optional<HardwareEncoder> EncoderManager::find_by_any_id(const std::string &id) const
{
	ensure_detected();
	if (id.empty()) {
		return std::nullopt;
	}
	for (const auto &enc : encoders_) {
		if (enc.simple_name == id || enc.obs_encoder_id == id) {
			return enc;
		}
	}
	return std::nullopt;
}

std::optional<HardwareEncoder> EncoderManager::current_recording_encoder(std::string *recorded_id) const
{
	if (recorded_id) {
		recorded_id->clear();
	}
	if (!obs_initialized()) {
		return std::nullopt;
	}
	config_t *cfg = obs_frontend_get_profile_config();
	if (!cfg) {
		return std::nullopt;
	}
	auto get = [cfg](const char *section, const char *key) {
		const char *v = config_get_string(cfg, section, key);
		return std::string(v ? v : "");
	};
	logic::RecordingEncoderConfig rc;
	rc.output_mode = get("Output", "Mode");
	rc.simple_rec_quality = get("SimpleOutput", "RecQuality");
	rc.simple_rec_encoder = get("SimpleOutput", "RecEncoder");
	rc.simple_stream_encoder = get("SimpleOutput", "StreamEncoder");
	rc.adv_rec_encoder = get("AdvOut", "RecEncoder");
	rc.adv_stream_encoder = get("AdvOut", "Encoder");
	const std::string id = logic::resolve_recording_encoder_id(rc);
	if (recorded_id) {
		*recorded_id = id;
	}
	return find_by_any_id(id);
}

bool EncoderManager::is_encoder_available(const std::string &simple_name) const
{
	ensure_detected();
	for (const auto &enc : encoders_) {
		if (enc.simple_name == simple_name && enc.is_functional) {
			return true;
		}
	}
	return false;
}

EncoderProfileOptions EncoderManager::get_recommended_production_defaults()
{
	EncoderProfileOptions options;
	options.fps = 60;
	options.recording_format = "hybrid_mp4";
	options.recording_quality = "HQ";
	options.replay_buffer_seconds = 60;
	options.replay_buffer_max_mb = 1024;

#ifdef _WIN32
	int screen_cx = GetSystemMetrics(SM_CXSCREEN);
	int screen_cy = GetSystemMetrics(SM_CYSCREEN);
	if (screen_cx > 0 && screen_cy > 0) {
		if (screen_cx >= 1920 && screen_cy >= 1080) {
			options.base_width = 1920;
			options.base_height = 1080;
			options.output_width = 1920;
			options.output_height = 1080;
		} else {
			// Do not force 1080p if display is smaller
			options.base_width = static_cast<uint32_t>(screen_cx);
			options.base_height = static_cast<uint32_t>(screen_cy);
			options.output_width = static_cast<uint32_t>(screen_cx);
			options.output_height = static_cast<uint32_t>(screen_cy);
		}
	} else {
		options.base_width = 1920;
		options.base_height = 1080;
		options.output_width = 1920;
		options.output_height = 1080;
	}
#else
	options.base_width = 1920;
	options.base_height = 1080;
	options.output_width = 1920;
	options.output_height = 1080;
#endif

	if (!detected_) {
		detect_encoders();
	}

	auto best = best_recommended_encoder();
	if (best) {
		options.encoder_simple_id = best->simple_name;
	} else {
		options.encoder_simple_id = "x264";
	}

	return options;
}

bool EncoderManager::can_safely_change_encoder() const
{
	// Changing encoder settings during active replay buffer is unsafe
	if (obs_frontend_replay_buffer_active()) {
		return false;
	}
	return true;
}

bool EncoderManager::write_profile_ini(const std::string &profile_dir,
				      const std::string &profile_name,
				      const EncoderProfileOptions &options,
				      bool overwrite)
{
	fs::path dir_path(profile_dir);
	if (!fs::exists(dir_path)) {
		std::error_code ec;
		if (!fs::create_directories(dir_path, ec)) {
			Logger::error("Failed to create profile directory: " + profile_dir);
			return false;
		}
	}

	fs::path ini_path = dir_path / "basic.ini";
	if (fs::exists(ini_path) && !overwrite) {
		Logger::warning("Profile basic.ini already exists and overwrite=false: " + to_utf8(ini_path));
		return false;
	}

	std::ofstream out(to_path(ini_path), std::ios::trunc);
	if (!out.is_open()) {
		Logger::error("Failed to open basic.ini for writing: " + to_utf8(ini_path));
		return false;
	}

	std::string esc_path = options.output_path;
	std::string replaced_path;
	for (char c : esc_path) {
		if (c == '\\') {
			replaced_path += "\\\\";
		} else {
			replaced_path += c;
		}
	}

	uint32_t base_cx = options.base_width & ~1u;
	uint32_t base_cy = options.base_height & ~1u;
	uint32_t out_cx = options.output_width & ~1u;
	uint32_t out_cy = options.output_height & ~1u;
	if (base_cx == 0) base_cx = 1920;
	if (base_cy == 0) base_cy = 1080;
	if (out_cx == 0) out_cx = 1920;
	if (out_cy == 0) out_cy = 1080;

	// Never upscale
	if (out_cx > base_cx) out_cx = base_cx;
	if (out_cy > base_cy) out_cy = base_cy;

	std::string scale_type = options.scale_type.empty() ? "lanczos" : options.scale_type;
	bool is_cbr = (options.rate_control == "cbr" || options.recording_quality == "Stream");

	out << "[General]\n";
	out << "Name=" << profile_name << "\n\n";

	out << "[Output]\n";
	out << "Mode=Simple\n\n";

	out << "[SimpleOutput]\n";
	if (!replaced_path.empty()) {
		out << "FilePath=" << replaced_path << "\n";
	}
	out << "RecFormat2=" << options.recording_format << "\n";
	out << "RecQuality=" << (is_cbr ? "Stream" : "HQ") << "\n";
	out << "RecEncoder=" << options.encoder_simple_id << "\n";
	if (is_cbr) {
		out << "VBitrate=" << options.video_bitrate_kbps << "\n";
	}
	out << "RecRB=true\n";
	out << "RecRBTime=" << options.replay_buffer_seconds << "\n";
	out << "RecRBSize=" << options.replay_buffer_max_mb << "\n";
	out << "RecRBPrefix=Replay\n";
	out << "StreamAudioEncoder=aac\n";
	out << "RecAudioEncoder=aac\n";
	out << "RecTracks=1\n\n";

	out << "[AdvOut]\n";
	if (!replaced_path.empty()) {
		out << "RecFilePath=" << replaced_path << "\n";
	}
	out << "RecFormat2=" << options.recording_format << "\n";
	out << "RecEncoder=" << options.encoder_simple_id << "\n";
	out << "RecTracks=1\n";
	if (is_cbr) {
		out << "RateControl=CBR\n";
		out << "RecBitrate=" << options.video_bitrate_kbps << "\n";
	} else {
		out << "RateControl=CQP\n";
		out << "CQP=" << options.cqp_value << "\n";
	}
	out << "KeyintSec=" << options.keyframe_interval_sec << "\n";
	out << "Preset=" << options.preset << "\n";
	out << "RecRB=true\n";
	out << "RecRBTime=" << options.replay_buffer_seconds << "\n";
	out << "RecRBSize=" << options.replay_buffer_max_mb << "\n\n";

	out << "[Video]\n";
	out << "BaseCX=" << base_cx << "\n";
	out << "BaseCY=" << base_cy << "\n";
	out << "OutputCX=" << out_cx << "\n";
	out << "OutputCY=" << out_cy << "\n";
	out << "FPSType=0\n";
	out << "FPSCommon=" << options.fps << "\n";
	out << "FPSInt=" << options.fps << "\n";
	out << "FPSNum=" << options.fps << "\n";
	out << "FPSDen=1\n";
	out << "ScaleType=" << scale_type << "\n";
	out << "ColorFormat=NV12\n";
	out << "ColorSpace=709\n";
	out << "ColorRange=Partial\n";
	out << "SdrWhiteLevel=300\n";
	out << "HdrNominalPeakLevel=1000\n";

	out.close();
	Logger::info("Wrote PlayTape profile: " + to_utf8(ini_path));
	return true;
}

std::string EncoderManager::get_primary_gpu_name() const
{
#ifdef _WIN32
	IDXGIFactory1 *factory = nullptr;
	if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)&factory)) && factory) {
		IDXGIAdapter1 *adapter = nullptr;
		for (UINT i = 0; factory->EnumAdapters1(i, &adapter) == S_OK; ++i) {
			DXGI_ADAPTER_DESC desc;
			if (SUCCEEDED(adapter->GetDesc(&desc))) {
				if (!(desc.VendorId == 0x1414 && desc.DeviceId == 0x8c)) {
					char name[256] = {0};
					WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name) - 1, nullptr, nullptr);
					adapter->Release();
					factory->Release();
					return std::string(name);
				}
			}
			adapter->Release();
		}
		factory->Release();
	}
#endif
	return {}; // UX-08: unknown GPU -> empty, the UI hides the badge
}

} // namespace playtape
