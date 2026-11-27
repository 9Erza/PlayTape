#include "playtape/logic/aspect_fit.hpp"

#include <algorithm>

namespace playtape::logic {

FitTransform compute_fit_transform(AspectRatioMode mode, float canvas_w, float canvas_h, uint32_t src_w,
				   uint32_t src_h)
{
	FitTransform t;
	if (mode == AspectRatioMode::Manual) {
		return t;
	}

	if (src_w == 0) src_w = static_cast<uint32_t>(canvas_w);
	if (src_h == 0) src_h = static_cast<uint32_t>(canvas_h);
	if (src_w == 0 || src_h == 0) {
		return t;
	}
	const float sw = static_cast<float>(src_w);
	const float sh = static_cast<float>(src_h);
	t.apply = true;

	switch (mode) {
	case AspectRatioMode::Fit:
	case AspectRatioMode::Fill: {
		// Fit keeps the whole image (letterbox/pillarbox); Fill covers the canvas (crops excess)
		const float s = (mode == AspectRatioMode::Fit) ? std::min(canvas_w / sw, canvas_h / sh)
							      : std::max(canvas_w / sw, canvas_h / sh);
		t.scale_x = s;
		t.scale_y = s;
		t.pos_x = (canvas_w - sw * s) * 0.5f;
		t.pos_y = (canvas_h - sh * s) * 0.5f;
		break;
	}
	case AspectRatioMode::Stretch:
		// Independent X/Y scale to the full canvas (4:3 stretched)
		t.scale_x = canvas_w / sw;
		t.scale_y = canvas_h / sh;
		break;
	case AspectRatioMode::Manual:
		break;
	}
	return t;
}

} // namespace playtape::logic
