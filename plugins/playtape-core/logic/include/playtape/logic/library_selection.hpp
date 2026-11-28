#pragma once

// UX-27: bulk actions in the clip library. The planner keeps permanent deletion
// honest: missing files and clips the Recycle Bin cannot accept are reported
// separately and never removed from the index behind the user's back.

#include <cstdint>
#include <string>
#include <vector>

namespace playtape::logic {

struct LibrarySelectionEntry {
	std::string id;
	uint64_t size_bytes = 0;
	bool file_exists = true;
	bool recycle_bin_accepts = true;
};

struct LibraryDeletePlan {
	std::vector<std::string> deletable_ids;
	std::vector<std::string> missing_ids;
	std::vector<std::string> not_recyclable_ids;
	uint64_t bytes_freed = 0;

	bool empty() const
	{
		return deletable_ids.empty() && missing_ids.empty() && not_recyclable_ids.empty();
	}
};

inline LibraryDeletePlan plan_library_bulk_delete(const std::vector<LibrarySelectionEntry> &entries)
{
	LibraryDeletePlan plan;
	for (const auto &entry : entries) {
		if (!entry.file_exists) {
			plan.missing_ids.push_back(entry.id);
		} else if (!entry.recycle_bin_accepts) {
			plan.not_recyclable_ids.push_back(entry.id);
		} else {
			plan.deletable_ids.push_back(entry.id);
			plan.bytes_freed += entry.size_bytes;
		}
	}
	return plan;
}

// Mixed selection gets favorited; only an all-favorite selection is unfavorited.
inline bool bulk_favorite_target(const std::vector<bool> &favorites)
{
	for (bool favorite : favorites) {
		if (!favorite) {
			return true;
		}
	}
	return false;
}

} // namespace playtape::logic
