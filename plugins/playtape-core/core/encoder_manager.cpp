#include "encoder_manager.hpp"
#include "logger.hpp"
#include "playtape/logic/encoder_selection.hpp"
#include <obs.hpp>
#include <obs-frontend-api.h>
#include <util/config-file.h>

#include <algorithm>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi.h>
#include <util/windows/ComPtr.hpp>
#endif

namespace playtape {

namespace {

// Preference order within a codec: NVIDIA, AMD (an AMD iGPU may sit next to an NVIDIA card), Intel.
std::vector<HardwareEncoder> encoder_candidates()
{
	constexpr auto amd = GpuVendor::AMD;
	constexpr auto nvidia = GpuVendor::NVIDIA;
	constexpr auto intel = GpuVendor::Intel;
	return {
		{"nvenc_av1", "obs_nvenc_av1_tex", "NVIDIA NVENC AV1", nvidia, true, false, true},
		{"amd_av1", "av1_texture_amf", "AMD AMF AV1", amd, true, false, true},
		{"qsv_av1", "obs_qsv11_av1", "Intel QuickSync AV1", intel, true, false, true},

		{"nvenc_hevc", "obs_nvenc_hevc_tex", "NVIDIA NVENC HEVC", nvidia, false, true, true},
		{"nvenc_hevc", "ffmpeg_hevc_nvenc", "NVIDIA NVENC HEVC (FFmpeg)", nvidia, false, true, true},
		{"amd_hevc", "h265_texture_amf", "AMD AMF HEVC", amd, false, true, true},
		{"qsv_hevc", "obs_qsv11_hevc", "Intel QuickSync HEVC", intel, false, true, true},

		{"nvenc", "obs_nvenc_h264_tex", "NVIDIA NVENC H.264", nvidia, false, false, true},
		{"nvenc", "ffmpeg_nvenc", "NVIDIA NVENC H.264", nvidia, false, false, true},
		{"amd", "h264_texture_amf", "AMD AMF H.264", amd, false, false, true},
		{"qsv", "obs_qsv11_v2", "Intel QuickSync H.264", intel, false, false, true},

		// Software fallback.
		{"x264", "obs_x264", "Software (x264)", GpuVendor::Unknown, false, false, false},
	};
}

std::vector<std::string> registered_encoder_ids()
{
	std::vector<std::string> ids;
	const char *id = nullptr;
	for (size_t index = 0; obs_enum_encoder_types(index, &id); ++index) {
		if (id) {
			ids.push_back(id);
		}
	}
	return ids;
}

// A temporary instance shows whether the driver can really create this encoder.
HardwareEncoder probed(HardwareEncoder encoder)
{
	obs_encoder_t *probe =
		obs_video_encoder_create(encoder.obs_encoder_id.c_str(), "playtape_probe_enc", nullptr, nullptr);
	encoder.is_functional = probe != nullptr;
	obs_encoder_release(probe);
	Logger::info("Detected video encoder: " + encoder.display_name + " (" + encoder.obs_encoder_id +
		     ") [functional=" + (encoder.is_functional ? "true" : "false") + "]");
	return encoder;
}

std::vector<HardwareEncoder> probed_candidates(const std::vector<std::string> &registered)
{
	std::vector<HardwareEncoder> found;
	for (auto &candidate : encoder_candidates()) {
		if (std::find(registered.begin(), registered.end(), candidate.obs_encoder_id) != registered.end()) {
			found.push_back(probed(candidate));
		}
	}
	return found;
}

std::string canonical_codec(const std::string &codec)
{
	if (codec == "h265") {
		return "hevc";
	}
	return codec == "avc" ? "h264" : codec;
}

const char *codec_of(const HardwareEncoder &encoder)
{
	if (encoder.is_av1) {
		return "av1";
	}
	return encoder.is_hevc ? "hevc" : "h264";
}

logic::RecordingEncoderConfig read_encoder_config(config_t *cfg)
{
	const auto get = [cfg](const char *section, const char *key) {
		const char *value = config_get_string(cfg, section, key);
		return std::string(value ? value : "");
	};
	logic::RecordingEncoderConfig config;
	config.output_mode = get("Output", "Mode");
	config.simple_rec_quality = get("SimpleOutput", "RecQuality");
	config.simple_rec_encoder = get("SimpleOutput", "RecEncoder");
	config.simple_stream_encoder = get("SimpleOutput", "StreamEncoder");
	config.adv_rec_encoder = get("AdvOut", "RecEncoder");
	config.adv_stream_encoder = get("AdvOut", "Encoder");
	return config;
}

// The id of the encoder the running replay buffer or recording really uses; empty when neither runs.
std::string active_video_encoder_id()
{
	for (auto *get_output : {obs_frontend_get_replay_buffer_output, obs_frontend_get_recording_output}) {
		const OBSOutputAutoRelease output = get_output();
		if (!output || !obs_output_active(output)) {
			continue;
		}
		if (const char *id = obs_encoder_get_id(obs_output_get_video_encoder(output))) {
			return id;
		}
	}
	return {};
}

#ifdef _WIN32
// Empty for the Microsoft Basic Render Driver and when the description is unavailable.
std::string hardware_adapter_name(IDXGIAdapter1 *adapter)
{
	DXGI_ADAPTER_DESC desc;
	if (FAILED(adapter->GetDesc(&desc))) {
		return {};
	}
	const bool software = desc.VendorId == 0x1414 && desc.DeviceId == 0x8c;
	if (software) {
		return {};
	}
	char name[256] = {0};
	WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name) - 1, nullptr, nullptr);
	return name;
}
#endif

} // namespace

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
	if (!obs_initialized()) {
		// Unit tests run without libobs: every candidate counts as usable.
		for (auto &candidate : encoder_candidates()) {
			candidate.is_functional = true;
			encoders_.push_back(candidate);
		}
		detected_ = true;
		return;
	}

	const std::vector<std::string> registered = registered_encoder_ids();
	if (registered.empty()) {
		// Encoder modules are not loaded yet: do not cache an empty list (E-04).
		Logger::warning("EncoderManager: no encoder types registered yet, detection postponed");
		return;
	}
	encoders_ = probed_candidates(registered);
	detected_ = true;
}

std::optional<HardwareEncoder> EncoderManager::best_recommended_encoder() const
{
	// DEC-1: H.264 first for compatibility.
	for (const char *codec : {"h264", "hevc", "av1"}) {
		if (auto encoder = find_best_for_codec(codec)) {
			return encoder;
		}
	}
	return std::nullopt;
}

std::optional<HardwareEncoder> EncoderManager::highest_quality_hardware_encoder() const
{
	for (const char *codec : {"av1", "hevc", "h264"}) {
		if (auto encoder = find_best_for_codec(codec)) {
			return encoder;
		}
	}
	return std::nullopt;
}

std::optional<HardwareEncoder> EncoderManager::find_best_for_codec(const std::string &codec) const
{
	ensure_detected();
	const std::string wanted = canonical_codec(codec);
	for (const auto &encoder : encoders_) {
		const bool usable = encoder.is_hardware && encoder.is_functional;
		if (usable && wanted == codec_of(encoder)) {
			return encoder;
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
	// While recording, the initialized encoder is the truth; the profile only says what was asked for.
	std::string id = active_video_encoder_id();
	if (id.empty()) {
		id = logic::resolve_recording_encoder_id(read_encoder_config(cfg));
	}
	if (recorded_id) {
		*recorded_id = id;
	}
	return find_by_any_id(logic::texture_encoder_of(id));
}

bool EncoderManager::hardware_recording_configured() const
{
	const auto encoder = current_recording_encoder();
	return encoder && encoder->is_hardware && encoder->is_functional;
}

std::string EncoderManager::get_primary_gpu_name() const
{
#ifdef _WIN32
	ComPtr<IDXGIFactory1> factory;
	if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.Assign())))) {
		return {};
	}
	ComPtr<IDXGIAdapter1> adapter;
	for (UINT i = 0; factory->EnumAdapters1(i, adapter.Assign()) == S_OK; ++i) {
		const std::string name = hardware_adapter_name(adapter);
		if (!name.empty()) {
			return name;
		}
	}
#endif
	return {}; // UX-08: unknown GPU -> empty, the UI hides the badge
}

} // namespace playtape
