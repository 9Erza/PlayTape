#pragma once

// T-09: framing of one HTTP request (CS2 GSI POST) that may arrive in several TCP chunks.

#include <cstddef>
#include <string_view>

namespace playtape::logic {

enum class HttpAssembleResult { Incomplete, Complete, TooLarge, BadRequest };

struct HttpFrame {
	HttpAssembleResult result = HttpAssembleResult::Incomplete;
	// Set only for Complete: where the body is and how much of the buffer this request used.
	size_t body_offset = 0;
	size_t body_length = 0;
	size_t consumed = 0;
};

// max_bytes limits both the buffered request and the announced Content-Length.
HttpFrame frame_http_request(std::string_view buffer, size_t max_bytes);

} // namespace playtape::logic
