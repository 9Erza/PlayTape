#pragma once

#include <util/base.h>
#include <util/config-file.h>

#include <string_view>

// PT-SYS-16: which SimpleOutput encoder a profile uses when the user has not chosen one.
// SimpleOutput knows only its own names ("amd", "nvenc", "qsv", ...); any other string silently
// records with x264 on the CPU. OBSBasic::InitBasicConfigDefaults2 calls apply_encoder_defaults.
namespace playtape::core {

/** First registered hardware encoder, H.264 first (DEC-1); "x264" when the PC has none. */
template<typename Registered> const char *default_simple_encoder(Registered registered)
{
	// NVIDIA before AMD: with an AMD iGPU next to an NVIDIA card the card renders the game.
	if (registered("obs_nvenc_h264_tex") || registered("ffmpeg_nvenc")) {
		return "nvenc";
	}
	if (registered("h264_texture_amf")) {
		return "amd";
	}
	return registered("obs_qsv11_v2") ? "qsv" : "x264";
}

/** SimpleOutput's name for a raw or legacy encoder id, or nullptr to keep the saved value. */
inline const char *simple_encoder_name_for(std::string_view id)
{
	static constexpr struct {
		std::string_view id;
		const char *name;
	} kNames[] = {
		{"h264_texture_amf", "amd"},         {"amd_amf_h264", "amd"},
		{"h265_texture_amf", "amd_hevc"},    {"av1_texture_amf", "amd_av1"},
		{"obs_nvenc_h264_tex", "nvenc"},     {"ffmpeg_nvenc", "nvenc"},
		{"jim_nvenc", "nvenc"},              {"obs_nvenc_hevc_tex", "nvenc_hevc"},
		{"ffmpeg_hevc_nvenc", "nvenc_hevc"}, {"jim_hevc", "nvenc_hevc"},
		{"obs_nvenc_av1_tex", "nvenc_av1"},  {"jim_av1", "nvenc_av1"},
		{"obs_qsv11", "qsv"},                {"obs_qsv11_v2", "qsv"},
		{"obs_qsv11_hevc", "qsv_hevc"},      {"obs_qsv11_av1", "qsv_av1"},
	};
	for (const auto &entry : kNames) {
		if (entry.id == id) {
			return entry.name;
		}
	}
	return nullptr;
}

/** Registers the defaults and repairs saved ids SimpleOutput cannot use; valid choices stay. */
template<typename Registered> void apply_encoder_defaults(config_t *config, Registered registered)
{
	const char *preferred = default_simple_encoder(registered);
	for (const char *key : {"StreamEncoder", "RecEncoder"}) {
		config_set_default_string(config, "SimpleOutput", key, preferred);
		const char *saved = config_get_string(config, "SimpleOutput", key);
		if (const char *name = simple_encoder_name_for(saved ? saved : "")) {
			blog(LOG_INFO, "[PlayTape] Saved %s '%s' is not a Simple mode encoder name; using '%s'", key,
			     saved, name);
			config_set_string(config, "SimpleOutput", key, name);
		}
	}
}

} // namespace playtape::core
