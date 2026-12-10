#pragma once

// UX-02: the three quality choices of the first-run wizard, turned into output size and FPS.

#include <cstdint>

namespace playtape::logic {

enum class QualityPreset { Light = 0, Standard = 1, High = 2 };

struct PresetOutput {
	uint32_t width = 1920;
	uint32_t height = 1080;
	uint32_t fps = 60;
};

// Light: at most 720p, 30 FPS. Standard: at most 1080p, 60 FPS. High: native resolution, 60 FPS.
// Downscaling keeps the display aspect ratio and even dimensions (encoders need them).
inline PresetOutput preset_output(QualityPreset preset, uint32_t display_w, uint32_t display_h)
{
	PresetOutput out;
	if (display_w == 0 || display_h == 0) {
		display_w = 1920;
		display_h = 1080;
	}
	out.width = display_w;
	out.height = display_h;
	const uint32_t height_limit = preset == QualityPreset::Light ? 720 : 1080;
	if (preset != QualityPreset::High && display_h > height_limit) {
		out.height = height_limit;
		out.width = static_cast<uint32_t>((static_cast<uint64_t>(display_w) * height_limit + display_h / 2) / display_h);
	}
	out.width &= ~1u;
	out.height &= ~1u;
	out.fps = (preset == QualityPreset::Light) ? 30 : 60;
	return out;
}

} // namespace playtape::logic
