#include "playtape/logic/release_info.hpp"

#include "playtape/logic/json_value.hpp"

#include <cctype>

namespace playtape::logic {

std::string normalize_release_tag(const std::string &tag)
{
	size_t begin = 0;
	size_t end = tag.size();
	while (begin < end && std::isspace(static_cast<unsigned char>(tag[begin]))) {
		++begin;
	}
	while (end > begin && std::isspace(static_cast<unsigned char>(tag[end - 1]))) {
		--end;
	}
	std::string out = tag.substr(begin, end - begin);
	if (!out.empty() && (out[0] == 'v' || out[0] == 'V')) {
		out.erase(0, 1);
	}
	return out;
}

bool parse_release_json(std::string_view json, ReleaseInfo &out, std::string &error)
{
	const auto root = JsonValue::parse(json);
	if (!root || !root->is_object()) {
		error = "invalid JSON";
		return false;
	}
	if ((*root)["draft"].as_bool() || (*root)["prerelease"].as_bool()) {
		error = "draft or pre-release";
		return false;
	}
	const std::string version = normalize_release_tag((*root)["tag_name"].as_string());
	const std::string &url = (*root)["html_url"].as_string();
	if (version.empty() || url.rfind("https://github.com/", 0) != 0) {
		error = "missing tag_name or html_url";
		return false;
	}
	out.version = version;
	out.url = url;
	out.name = (*root)["name"].as_string();
	out.published_at = (*root)["published_at"].as_string();
	return true;
}

} // namespace playtape::logic
