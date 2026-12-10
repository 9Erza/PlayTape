// T-09: libFuzzer entry point for the parsers of outside data. Local use only:
//   cmake -S plugins/playtape-core/logic -B build-fuzz -DPLAYTAPE_LOGIC_FUZZ=ON   (Clang or MSVC)
//   cmake --build build-fuzz --config RelWithDebInfo --target fuzz-playtape-parsers
//   fuzz-playtape-parsers -max_total_time=60 -max_len=4096
#include "playtape/logic/cs2_gsi.hpp"
#include "playtape/logic/ffprobe_output.hpp"
#include "playtape/logic/http_request.hpp"
#include "playtape/logic/release_info.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	using namespace playtape::logic;
	const std::string_view input(reinterpret_cast<const char *>(data), size);

	const HttpFrame frame = frame_http_request(input, 4096);
	if (frame.result == HttpAssembleResult::Complete &&
	    (frame.consumed > size || frame.body_offset + frame.body_length != frame.consumed)) {
		std::abort();
	}

	Cs2GsiPayload gsi;
	parse_cs2_gsi(input, gsi);
	ProbeInfo probe;
	parse_ffprobe_output(input, probe);
	ReleaseInfo release;
	std::string error;
	parse_release_json(input, release, error);
	return 0;
}
