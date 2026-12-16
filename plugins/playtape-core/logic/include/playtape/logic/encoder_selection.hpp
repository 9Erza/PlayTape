#pragma once

// E-04: which encoder OBS will actually use for recording / replay buffer,
// derived from the profile (basic.ini) keys. Pure logic, no OBS calls.

#include <string>

namespace playtape::logic {

struct RecordingEncoderConfig {
	std::string output_mode;           // [Output] Mode: "Simple" or "Advanced"
	std::string simple_rec_quality;    // [SimpleOutput] RecQuality: "Stream", "Small", "HQ", "Lossless"
	std::string simple_rec_encoder;    // [SimpleOutput] RecEncoder, e.g. "amd", "nvenc_av1", "x264"
	std::string simple_stream_encoder; // [SimpleOutput] StreamEncoder
	std::string adv_rec_encoder;       // [AdvOut] RecEncoder, OBS encoder id or "none"
	std::string adv_stream_encoder;    // [AdvOut] Encoder, OBS encoder id
};

// Returns the encoder id OBS uses for recording: a "simple" name in Simple mode
// (e.g. "amd_av1") or an OBS encoder id in Advanced mode (e.g. "h264_texture_amf").
// Empty when it cannot be determined (e.g. lossless recording, missing keys).
std::string resolve_recording_encoder_id(const RecordingEncoderConfig &cfg);

// Codec key of an encoder id ("h264", "hevc" or "av1"); accepts simple names and OBS ids.
// Empty when unknown.
std::string codec_of_encoder_id(const std::string &encoder_id);

// At start OBS may reroute a texture encoder to its system-memory variant (still the same hardware).
// Returns the texture encoder id for such a variant, otherwise the id itself.
std::string texture_encoder_of(const std::string &active_id);

// UX-08: compact GPU name for badges, e.g. "AMD Radeon RX 9070 XT" -> "Radeon RX 9070 XT",
// "NVIDIA GeForce RTX 4070" -> "GeForce RTX 4070", "Intel(R) Arc(TM) A770 Graphics" -> "Intel Arc A770 Graphics".
// Empty input stays empty (callers hide the badge).
std::string short_gpu_name(const std::string &full_name);

} // namespace playtape::logic
