#pragma once

// REL-04 / T-09: parsing of the GitHub Releases answer.

#include <string>
#include <string_view>

namespace playtape::logic {

struct ReleaseInfo {
	std::string version;      // "0.19.0-m6" (tag without a leading "v")
	std::string url;          // release page (html_url)
	std::string name;         // release title
	std::string published_at; // ISO 8601
};

// "v0.19.0" -> "0.19.0"; surrounding spaces removed.
std::string normalize_release_tag(const std::string &tag);

// Parses the JSON of GET /repos/{owner}/{repo}/releases/latest. Drafts and pre-releases are rejected.
bool parse_release_json(std::string_view json, ReleaseInfo &out, std::string &error);

} // namespace playtape::logic
