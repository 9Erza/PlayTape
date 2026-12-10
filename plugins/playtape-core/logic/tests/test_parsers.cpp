// T-09: parsers of data from outside the program (HTTP, JSON, ffprobe, GitHub).
#include "pt_check.hpp"
#include "playtape/logic/cs2_gsi.hpp"
#include "playtape/logic/ffprobe_output.hpp"
#include "playtape/logic/http_request.hpp"
#include "playtape/logic/json_value.hpp"
#include "playtape/logic/release_info.hpp"

#include <cstdint>
#include <iostream>
#include <string>

using namespace playtape::logic;

namespace {

HttpAssembleResult http_result(const std::string &request, size_t max_bytes = 1024)
{
	return frame_http_request(request, max_bytes).result;
}

std::string http_body(const std::string &request)
{
	const HttpFrame f = frame_http_request(request, 1024);
	return f.result == HttpAssembleResult::Complete ? request.substr(f.body_offset, f.body_length)
							: std::string("<none>");
}

void test_http_request()
{
	using R = HttpAssembleResult;
	const std::string full = "POST / HTTP/1.1\r\nHost: x\r\ncontent-LENGTH: 4\r\n\r\nabcd";
	PT_CHECK(http_body(full) == "abcd");
	PT_CHECK(frame_http_request(full, 1024).consumed == full.size());
	// Every truncation (headers or body) waits for more data.
	for (size_t n = 0; n < full.size(); ++n) {
		PT_CHECK(http_result(full.substr(0, n)) == R::Incomplete);
	}
	// Bytes of a following request are left in the buffer.
	PT_CHECK(frame_http_request(full + "POST", 1024).consumed == full.size());

	// No body.
	PT_CHECK(http_body("POST / HTTP/1.1\r\nContent-Length: 0\r\n\r\n").empty());
	PT_CHECK(http_body("POST / HTTP/1.1\r\n\r\n").empty());
	PT_CHECK(http_result("POST / HTTP/1.1\r\nContent-Length: 5\r\n\r\n") == R::Incomplete);
	// No Content-Length: everything after the headers.
	PT_CHECK(http_body("POST /\n\n{}\r\n\r\nmore") == "{}\r\n\r\nmore");

	// Huge Content-Length, including values that overflow every integer type.
	PT_CHECK(http_result("POST /\r\nContent-Length: 1025\r\n\r\n") == R::TooLarge);
	PT_CHECK(http_result("POST /\r\nContent-Length: 4294967296\r\n\r\n") == R::TooLarge);
	PT_CHECK(http_result("POST /\r\nContent-Length: 18446744073709551620\r\n\r\n") == R::TooLarge);
	PT_CHECK(http_result("POST /\r\nContent-Length: " + std::string(500, '9') + "\r\n\r\n") == R::TooLarge);
	PT_CHECK(http_result("POST /\r\nContent-Length: 0000000004\r\n\r\nabcd") == R::Complete);
	PT_CHECK(http_result("POST /\r\nContent-Length: 3\r\n\r\nabc", 4) == R::TooLarge); // buffer over the limit
	PT_CHECK(http_result("x", 0) == R::TooLarge);

	// Malformed Content-Length.
	for (const char *bad : {"-1", "abc", "", "+5", "5x", "1 2"}) {
		PT_CHECK(http_result(std::string("POST /\r\nContent-Length: ") + bad + "\r\n\r\n") == R::BadRequest);
	}
	std::cout << "[PASS] logic: HTTP request framing (T-09)" << std::endl;
}

void test_json_value()
{
	const auto doc = JsonValue::parse("\xEF\xBB\xBF {\"a\":[1,-2.5e2,true,null],\"b\":{\"c\":\"x\\n\\u0105\"},"
					  "\"d\":1,\"d\":2} ");
	PT_CHECK(doc.has_value());
	if (doc) {
		PT_CHECK((*doc)["a"].elements().size() == 4);
		if ((*doc)["a"].elements().size() == 4) {
			PT_CHECK((*doc)["a"].elements()[1].as_double() == -250.0);
			PT_CHECK((*doc)["a"].elements()[2].as_bool());
		}
		PT_CHECK((*doc)["b"]["c"].as_string() == "x\n\xC4\x85");
		PT_CHECK((*doc)["d"].as_int() == 2); // last duplicate wins
		PT_CHECK((*doc)["missing"]["deeper"].as_int(-7) == -7);
		PT_CHECK((*doc)["b"].as_int(3) == 3);
		PT_CHECK((*doc)["b"].elements().empty());
	}
	const auto string_of = [](const char *json) {
		const auto v = JsonValue::parse(json);
		return v ? v->as_string() : std::string("<invalid>");
	};
	PT_CHECK(string_of("\"\\ud83d\\ude00\"") == "\xF0\x9F\x98\x80");
	PT_CHECK(string_of("\"\\ud800\"") == "\xEF\xBF\xBD");
	for (const char *not_int : {"1.5", "1e300", "-1e300", "\"1\""}) {
		const auto v = JsonValue::parse(not_int);
		PT_CHECK(v && v->as_int(9) == 9);
	}

	for (const char *bad : {"", " ", "{", "}", "[1,]", "{\"a\":1,}", "{\"a\"}", "{a:1}", "{\"a\":}", "\"abc",
				"\"a\nb\"", "\"\\x\"", "\"\\u12\"", "01", "1.", ".5", "-", "1e", "1e999", "NaN", "tru",
				"{} {}", "[1 2]"}) {
		PT_CHECK(!JsonValue::parse(bad).has_value());
	}
	// Nesting is bounded, so hostile input cannot overflow the stack.
	const int depth = JsonValue::kMaxDepth;
	PT_CHECK(JsonValue::parse(std::string(depth, '[') + std::string(depth, ']')).has_value());
	PT_CHECK(!JsonValue::parse(std::string(depth + 1, '[') + std::string(depth + 1, ']')).has_value());
	PT_CHECK(!JsonValue::parse(std::string(1000000, '[')).has_value());
	std::cout << "[PASS] logic: JSON reader, valid and malformed input (T-09)" << std::endl;
}

void test_cs2_gsi()
{
	Cs2GsiPayload p;
	PT_CHECK(parse_cs2_gsi(R"({"auth":{"token":"t"},"map":{"round":3,"phase":"live"},"round":{"phase":"over"},
		"player":{"state":{"round_kills":2,"round_killhs":1},"match_stats":{"mvps":4}}})",
			       p));
	PT_CHECK(p.auth_token == "t" && p.map_round == 3 && p.round_phase == "over");
	PT_CHECK(p.round_kills == 2 && p.round_killhs == 1 && p.mvps == 4);

	PT_CHECK(parse_cs2_gsi(R"({"map":{"phase":"warmup"}})", p));
	PT_CHECK(p.auth_token.empty() && p.map_round == -1 && p.round_phase == "warmup" && p.round_kills == 0);
	// Wrong types behave like missing fields.
	PT_CHECK(parse_cs2_gsi(R"({"auth":"t","map":{"round":"3"},"player":[1]})", p));
	PT_CHECK(p.auth_token.empty() && p.map_round == -1);

	for (const char *bad : {"", "not json", "[]", "1", R"({"auth":{"token":"t")"}) {
		PT_CHECK(!parse_cs2_gsi(bad, p));
	}
	std::cout << "[PASS] logic: CS2 GSI payload (T-09)" << std::endl;
}

void test_ffprobe_output()
{
	ProbeInfo info;
	PT_CHECK(parse_ffprobe_output(R"({"format":{"duration":"12.5","size":"1000"},"streams":[
		{"codec_type":"video","width":2560,"height":1440,"codec_name":"av1","r_frame_rate":"60000/1001"},
		{"codec_type":"audio"},{"codec_type":"audio"}]})",
				      info));
	PT_CHECK(info.duration_seconds == 12.5 && info.size_bytes == 1000u && info.audio_tracks == 2);
	PT_CHECK(info.video && info.video->width == 2560 && info.video->height == 1440 &&
		 info.video->codec == "av1" && info.video->fps == 60);

	PT_CHECK(parse_ffprobe_output("{}", info));
	PT_CHECK(!info.duration_seconds && !info.size_bytes && !info.video && info.audio_tracks == 0);

	PT_CHECK(parse_ffprobe_output(R"({"format":{"duration":"N/A","size":"-1"},"streams":[
		{"codec_type":"video","r_frame_rate":"0/0"}]})",
				      info));
	PT_CHECK(!info.duration_seconds && !info.size_bytes);
	PT_CHECK(info.video && info.video->fps == 0);
	for (const char *rate : {"30/0", "abc", "1e300/1", "99999999999999999999", "-5"}) {
		// DEV-06: built outside PT_CHECK; MSVC's preprocessor breaks on this raw string inside a macro argument.
		const std::string json = std::string("{\"streams\":[{\"codec_type\":\"video\",\"r_frame_rate\":\"") +
					 rate + "\"}]}";
		PT_CHECK(parse_ffprobe_output(json, info));
		PT_CHECK(info.video && info.video->fps == 0);
	}
	PT_CHECK(parse_ffprobe_output(R"({"streams":[{"codec_type":"video"}]})", info));
	PT_CHECK(info.video && !info.video->fps);

	PT_CHECK(!parse_ffprobe_output("", info));
	PT_CHECK(!parse_ffprobe_output("not json", info));
	PT_CHECK(!parse_ffprobe_output(R"({"format":{"duration":"12.5")", info)); // killed ffprobe
	std::cout << "[PASS] logic: ffprobe output (T-09)" << std::endl;
}

void test_release_info()
{
	ReleaseInfo info;
	std::string error;
	PT_CHECK(parse_release_json(
		R"({"tag_name":" v99.0.0 ","html_url":"https://github.com/9Erza/PlayTape/releases/tag/v99.0.0",
		"name":"PlayTape 99","published_at":"2027-01-01T00:00:00Z","draft":false,"prerelease":false})",
		info, error));
	PT_CHECK(info.version == "99.0.0" && info.name == "PlayTape 99");
	PT_CHECK(info.url == "https://github.com/9Erza/PlayTape/releases/tag/v99.0.0");
	PT_CHECK(info.published_at == "2027-01-01T00:00:00Z");
	PT_CHECK(normalize_release_tag("V1.2") == "1.2");
	PT_CHECK(normalize_release_tag("   ").empty());

	for (const char *bad : {"", "not json", "[]", R"({"tag_name":"v1.0.0")"}) {
		PT_CHECK(!parse_release_json(bad, info, error));
		PT_CHECK(error == "invalid JSON");
	}
	PT_CHECK(!parse_release_json(R"({"draft":true})", info, error));
	PT_CHECK(error == "draft or pre-release");
	for (const char *bad : {R"({"message":"Not Found"})", R"({"tag_name":"v","html_url":"https://github.com/x"})",
				R"({"tag_name":"v1","html_url":"https://github.com.evil.example/x"})",
				R"({"tag_name":1,"html_url":"https://github.com/x"})"}) {
		PT_CHECK(!parse_release_json(bad, info, error));
		PT_CHECK(error == "missing tag_name or html_url");
	}
	PT_CHECK(info.version == "99.0.0"); // failures leave the output alone
	std::cout << "[PASS] logic: GitHub release answer (T-09)" << std::endl;
}

// Short deterministic fuzz, so ASan/UBSan in CI see damaged input (libFuzzer: logic/fuzz/).
void test_parsers_mutated_input()
{
	const std::string seeds[] = {
		"POST / HTTP/1.1\r\nContent-Length: 2\r\n\r\n{}",
		R"({"auth":{"token":"t"},"map":{"round":3},"player":{"state":{"round_kills":2}}})",
		R"({"format":{"duration":"12.5"},"streams":[{"codec_type":"video","r_frame_rate":"60/1"}]})",
		R"({"tag_name":"v1","html_url":"https://github.com/x","name":"\ud83d\ude00","n":-1.5e+3})",
	};
	uint32_t state = 1;
	const auto next = [&state]() {
		state = state * 1664525u + 1013904223u;
		return state >> 8;
	};
	for (const std::string &seed : seeds) {
		for (int i = 0; i < 1000; ++i) {
			std::string input = seed;
			for (uint32_t edits = 1 + next() % 4; edits > 0 && !input.empty(); --edits) {
				const size_t at = next() % input.size();
				switch (next() % 4) {
				case 0: input.resize(at); break;
				case 1: input[at] = static_cast<char>(next() % 256); break;
				case 2: input.erase(at, 1 + next() % 8); break;
				default: input.insert(at, input.substr(next() % input.size(), 16)); break;
				}
			}
			const HttpFrame f = frame_http_request(input, 4096);
			PT_CHECK(f.result != HttpAssembleResult::Complete ||
				 (f.consumed <= input.size() && f.body_offset + f.body_length == f.consumed));
			Cs2GsiPayload gsi;
			parse_cs2_gsi(input, gsi);
			ProbeInfo probe;
			parse_ffprobe_output(input, probe);
			ReleaseInfo release;
			std::string error;
			parse_release_json(input, release, error);
		}
	}
	std::cout << "[PASS] logic: parsers survive mutated input (T-09)" << std::endl;
}

} // namespace

void run_parser_tests()
{
	test_http_request();
	test_json_value();
	test_cs2_gsi();
	test_ffprobe_output();
	test_release_info();
	test_parsers_mutated_input();
}
