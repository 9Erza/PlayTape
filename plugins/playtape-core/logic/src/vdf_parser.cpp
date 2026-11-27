#include "playtape/logic/vdf_parser.hpp"

#include <cctype>
#include <sstream>

namespace playtape::logic {

// Helper: Trim whitespace and quotes
std::string trim_tokens(std::string_view str)
{
	size_t start = 0;
	while (start < str.size() && (std::isspace(static_cast<unsigned char>(str[start])) || str[start] == '"')) {
		start++;
	}
	size_t end = str.size();
	while (end > start && (std::isspace(static_cast<unsigned char>(str[end - 1])) || str[end - 1] == '"')) {
		end--;
	}
	return std::string(str.substr(start, end - start));
}

// Minimal, resilient parser for Valve KeyValues (VDF / ACF)
// Extracts key-value string pairs from simple or nested VDF structures
std::vector<std::pair<std::string, std::string>> parse_vdf_key_values(const std::string &content)
{
	std::vector<std::pair<std::string, std::string>> result;
	std::istringstream stream(content);
	std::string line;

	while (std::getline(stream, line)) {
		// Strip comments
		size_t comment_pos = line.find("//");
		if (comment_pos != std::string::npos) {
			line = line.substr(0, comment_pos);
		}

		// Find first quoted string
		size_t q1 = line.find('"');
		if (q1 == std::string::npos) {
			continue;
		}
		size_t q2 = line.find('"', q1 + 1);
		if (q2 == std::string::npos) {
			continue;
		}
		std::string key = line.substr(q1 + 1, q2 - q1 - 1);

		// Find second quoted string
		size_t q3 = line.find('"', q2 + 1);
		if (q3 == std::string::npos) {
			// This might be a section header like "AppState" or "libraryfolders"
			continue;
		}
		size_t q4 = line.find('"', q3 + 1);
		if (q4 == std::string::npos) {
			continue;
		}
		std::string val = line.substr(q3 + 1, q4 - q3 - 1);

		result.emplace_back(std::move(key), std::move(val));
	}

	return result;
}

// Lightweight JSON string field extractor (avoids heavy dependencies for simple manifest reading)
std::string extract_json_string_field(const std::string &json, const std::string &key)
{
	std::string search = "\"" + key + "\"";
	size_t key_pos = json.find(search);
	if (key_pos == std::string::npos) {
		return "";
	}

	size_t colon_pos = json.find(':', key_pos + search.size());
	if (colon_pos == std::string::npos) {
		return "";
	}

	size_t quote_start = json.find('"', colon_pos + 1);
	if (quote_start == std::string::npos) {
		return "";
	}

	size_t quote_end = quote_start + 1;
	while (quote_end < json.size()) {
		if (json[quote_end] == '"' && json[quote_end - 1] != '\\') {
			break;
		}
		quote_end++;
	}

	if (quote_end >= json.size()) {
		return "";
	}

	std::string value = json.substr(quote_start + 1, quote_end - quote_start - 1);

	// Unescape forward slashes and escaped backslashes
	std::string unescaped;
	unescaped.reserve(value.size());
	for (size_t i = 0; i < value.size(); ++i) {
		if (value[i] == '\\' && i + 1 < value.size()) {
			if (value[i + 1] == '\\' || value[i + 1] == '/' || value[i + 1] == '"') {
				unescaped.push_back(value[i + 1]);
				i++;
				continue;
			}
		}
		unescaped.push_back(value[i]);
	}

	return unescaped;
}

} // namespace playtape::logic
