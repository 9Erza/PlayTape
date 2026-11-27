#pragma once

// T-02: pure C++ parsers used by the game catalog (Steam VDF/ACF, Epic .item manifests).

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace playtape::logic {

// Trim whitespace and quotes
std::string trim_tokens(std::string_view str);

// Minimal, resilient parser for Valve KeyValues (VDF / ACF): flat list of "key" "value" pairs
std::vector<std::pair<std::string, std::string>> parse_vdf_key_values(const std::string &content);

// Lightweight JSON string field extractor (Epic .item manifests)
std::string extract_json_string_field(const std::string &json, const std::string &key);

} // namespace playtape::logic
