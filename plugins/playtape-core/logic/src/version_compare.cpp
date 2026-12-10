#include "playtape/logic/version_compare.hpp"

#include <cctype>
#include <cstdlib>
#include <sstream>

namespace playtape::logic {

SemVer parse_semver(const std::string &v)
{
	SemVer sv;
	if (v.empty()) return sv;

	// Extract leading digits and dots
	std::string num_part;
	for (char c : v) {
		if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
			num_part += c;
		} else {
			break;
		}
	}

	std::stringstream ss(num_part);
	std::string item;
	if (std::getline(ss, item, '.')) sv.major = std::atoi(item.c_str());
	if (std::getline(ss, item, '.')) sv.minor = std::atoi(item.c_str());
	if (std::getline(ss, item, '.')) sv.patch = std::atoi(item.c_str());
	return sv;
}

bool is_prerelease_version(const std::string &v)
{
	size_t i = 0;
	if (i < v.size() && (v[i] == 'v' || v[i] == 'V')) {
		++i;
	}
	while (i < v.size() && (std::isdigit(static_cast<unsigned char>(v[i])) || v[i] == '.')) {
		++i;
	}
	return i < v.size() && v[i] == '-';
}

bool is_newer_version(const std::string &candidate_ver, uint32_t candidate_build,
		      const std::string &current_ver, uint32_t current_build)
{
	SemVer cand = parse_semver(candidate_ver);
	SemVer curr = parse_semver(current_ver);

	if (cand.major > curr.major) return true;
	if (cand.major < curr.major) return false;

	if (cand.minor > curr.minor) return true;
	if (cand.minor < curr.minor) return false;

	if (cand.patch > curr.patch) return true;
	if (cand.patch < curr.patch) return false;

	// If semver is identical, compare build number
	return (candidate_build > current_build);
}

} // namespace playtape::logic
