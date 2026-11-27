#pragma once

// T-02b: scene-item fit math for the game capture source (used by CaptureStateManager).

#include <cstdint>

namespace playtape::logic {

enum class AspectRatioMode {
	Fit = 0,     // Preserve aspect ratio with letterbox/pillarbox
	Fill = 1,    // Uniform scale to fill 16:9 canvas (crop)
	Stretch = 2, // Stretch to canvas (independent X/Y, e.g. 1920x1440/1280x960 4:3 stretched to 16:9)
	Manual = 3   // Manual transform set by user (never automatically overridden)
};

struct FitTransform {
	bool apply = false; // false for Manual: leave the user's transform alone
	float pos_x = 0.0f;
	float pos_y = 0.0f;
	float scale_x = 1.0f;
	float scale_y = 1.0f;
};

// src_w/src_h are the (already cropped) source size; 0 means "same as canvas".
FitTransform compute_fit_transform(AspectRatioMode mode, float canvas_w, float canvas_h, uint32_t src_w,
				   uint32_t src_h);

} // namespace playtape::logic
