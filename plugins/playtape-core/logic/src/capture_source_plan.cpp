#include "playtape/logic/capture_source_plan.hpp"

namespace playtape::logic {

bool is_capture_source_id(std::string_view source_id)
{
	return source_id == "game_capture" || source_id == "window_capture" || source_id == "monitor_capture";
}

CaptureSourcePlan plan_capture_source(const std::vector<CaptureSourceEntry> &items, std::string_view target_id)
{
	CaptureSourcePlan plan;
	for (int i = 0; i < static_cast<int>(items.size()); ++i) {
		const CaptureSourceEntry &entry = items[static_cast<size_t>(i)];
		if (!is_capture_source_id(entry.source_id)) {
			continue;
		}
		if (!entry.managed) {
			++plan.foreign_capture_sources;
			continue;
		}
		if (plan.managed_index < 0) {
			plan.managed_index = i;
		}
	}

	if (plan.managed_index < 0) {
		plan.action = CaptureSourcePlan::Action::Create;
	} else if (items[static_cast<size_t>(plan.managed_index)].source_id == target_id) {
		plan.action = CaptureSourcePlan::Action::Reuse;
	} else {
		plan.action = CaptureSourcePlan::Action::Replace;
	}
	return plan;
}

} // namespace playtape::logic
