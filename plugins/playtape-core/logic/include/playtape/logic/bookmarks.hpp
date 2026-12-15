#pragma once

// UX-13: "mark the moment". During a game the user presses a hotkey; the time is remembered (in
// memory only). When a replay is saved, the newest mark inside the saved window becomes the clip's
// highlight marker, shown on the editor timeline. Marks older than the replay buffer are dropped,
// so nothing outlives the buffer unless a clip is saved (privacy).

#include <algorithm>
#include <cstdint>
#include <vector>

namespace playtape::logic {

class BookmarkLog {
public:
	void add(int64_t now_ms) { marks_.push_back(now_ms); }

	// Drops marks older than `keep_ms` (the buffer length plus some slack).
	void prune(int64_t now_ms, int64_t keep_ms)
	{
		marks_.erase(std::remove_if(marks_.begin(), marks_.end(),
					    [&](int64_t m) { return m < now_ms - keep_ms || m > now_ms; }),
			     marks_.end());
	}

	void clear() { marks_.clear(); }

	// Age of every mark in seconds, for the capture deck tape.
	std::vector<double> ages_seconds(int64_t now_ms) const
	{
		std::vector<double> ages;
		for (const int64_t m : marks_) ages.push_back(static_cast<double>(now_ms - m) / 1000.0);
		return ages;
	}
	size_t size() const { return marks_.size(); }

	// Seconds between the newest mark and the end of a clip that ends at `end_ms` and lasts
	// `duration_sec`; -1 when no mark falls inside the clip.
	double seconds_before_end(int64_t end_ms, double duration_sec) const
	{
		double best = -1.0;
		for (int64_t m : marks_) {
			if (m > end_ms) continue;
			const double before = static_cast<double>(end_ms - m) / 1000.0;
			if (before <= duration_sec && (best < 0.0 || before < best)) best = before;
		}
		return best;
	}

private:
	std::vector<int64_t> marks_;
};

// Position of a mark inside a clip of `duration_sec` given how long before the clip's end it was;
// -1 when it does not fit (e.g. a short clip trimmed to the last seconds).
inline double marker_offset_in_clip(double seconds_before_end, double duration_sec)
{
	if (seconds_before_end < 0.0 || duration_sec <= 0.0 || seconds_before_end > duration_sec) return -1.0;
	return duration_sec - seconds_before_end;
}

} // namespace playtape::logic
