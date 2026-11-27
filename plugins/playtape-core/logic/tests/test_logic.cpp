// T-02: unit tests for playtape-logic. Pure C++, runs on Windows and Linux.
#include "pt_check.hpp"
#include "playtape/logic/vdf_parser.hpp"
#include "playtape/logic/version_compare.hpp"
#include "playtape/logic/window_string.hpp"

#include <iostream>

using namespace playtape::logic;

static void test_vdf_parser()
{
	const std::string vdf = R"("libraryfolders"
{
	"0"
	{
		"path"		"C:\\Program Files (x86)\\Steam"   // comment
		"label"		""
	}
	"1"
	{
		"path"		"D:\\SteamLibrary"
	}
})";
	auto kvs = parse_vdf_key_values(vdf);
	int paths = 0;
	for (const auto &[k, v] : kvs) {
		if (k == "path") {
			++paths;
		}
	}
	PT_CHECK(paths == 2);
	PT_CHECK(!kvs.empty() && kvs.front().first == "path");

	const std::string acf = R"("AppState"
{
	"appid"		"730"
	"name"		"Counter-Strike 2"
	"installdir"		"Counter-Strike Global Offensive"
})";
	auto app = parse_vdf_key_values(acf);
	PT_CHECK(app.size() == 3);
	PT_CHECK(app[0].first == "appid" && app[0].second == "730");
	PT_CHECK(app[1].second == "Counter-Strike 2");

	PT_CHECK(trim_tokens("  \"hello\"  ") == "hello");

	const std::string item = R"({"DisplayName": "Fortnite", "InstallLocation": "C:\\Epic\\Fortnite", "LaunchExecutable": "FortniteGame/Binaries/Win64/FortniteClient-Win64-Shipping.exe"})";
	PT_CHECK(extract_json_string_field(item, "DisplayName") == "Fortnite");
	PT_CHECK(extract_json_string_field(item, "InstallLocation") == "C:\\Epic\\Fortnite");
	PT_CHECK(extract_json_string_field(item, "Missing").empty());
	std::cout << "[PASS] logic: VDF/ACF and Epic manifest parsing" << std::endl;
}

static void test_version_compare()
{
	PT_CHECK(is_newer_version("0.12.0", 1200, "0.11.0", 1100));
	PT_CHECK(!is_newer_version("0.10.0", 1000, "0.11.0", 1100));
	PT_CHECK(!is_newer_version("0.11.0", 1100, "0.11.0", 1100));
	PT_CHECK(is_newer_version("0.11.0", 1101, "0.11.0", 1100));
	PT_CHECK(is_newer_version("1.0.0", 0, "0.99.99-m9", 9999));
	const SemVer sv = parse_semver("0.18.2-m5f");
	PT_CHECK(sv.major == 0 && sv.minor == 18 && sv.patch == 2);
	std::cout << "[PASS] logic: semver comparison" << std::endl;
}

static void test_window_string()
{
	PT_CHECK(format_obs_window_string("Call of Duty: HQ", "Class", "cod.exe") == "Call of Duty#3A HQ:Class:cod.exe");
	PT_CHECK(format_obs_window_string("", "", "cs2.exe") == "::cs2.exe");
	PT_CHECK(encode_obs_window_field("#3A") == "#223A");
	std::cout << "[PASS] logic: OBS window string encoding" << std::endl;
}

int main()
{
	test_vdf_parser();
	test_version_compare();
	test_window_string();
	const int failures = playtape::tests::pt_failures();
	std::cout << "playtape-logic tests: " << failures << " failures" << std::endl;
	return failures == 0 ? 0 : 1;
}
