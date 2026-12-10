#pragma once

#include <cstdint>
#include <string>

namespace playtape::logic {

// Simple semver triplet parser: "0.11.0" or "0.11.0-m4a" -> {0, 11, 0}
struct SemVer {
	int major = 0;
	int minor = 0;
	int patch = 0;
};

SemVer parse_semver(const std::string &v);

// true for versions with a pre-release suffix, e.g. "0.20.0-alpha.1" or "0.19.0-m12".
// Build metadata ("+...") is not a pre-release.
bool is_prerelease_version(const std::string &v);

// true when candidate is strictly newer (semver, then build number)
bool is_newer_version(const std::string &candidate_ver, uint32_t candidate_build, const std::string &current_ver,
		      uint32_t current_build);

} // namespace playtape::logic
