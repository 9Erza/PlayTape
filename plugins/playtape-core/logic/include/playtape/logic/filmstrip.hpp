#pragma once

// ED-03: where the editor's filmstrip takes its frames. The timeline paints `count` equal tiles, so
// each frame comes from the middle of its tile. Each time is a separate input seek in one ffmpeg run,
// which is fast for long recordings and always yields `count` frames (an fps filter decoded the whole
// clip and sometimes produced one frame fewer).

#include <vector>

namespace playtape::logic {

inline std::vector<double> filmstrip_seek_times(double duration_sec, int count)
{
	std::vector<double> out;
	if (duration_sec <= 0.0 || count <= 0) {
		return out;
	}
	out.reserve(static_cast<size_t>(count));
	for (int i = 0; i < count; ++i) {
		out.push_back((i + 0.5) * duration_sec / count);
	}
	return out;
}

} // namespace playtape::logic
