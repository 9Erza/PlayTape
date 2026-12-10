#include "playtape/logic/http_request.hpp"

#include <cctype>

namespace playtape::logic {

namespace {

std::string_view trimmed(std::string_view s)
{
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
		s.remove_prefix(1);
	}
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
		s.remove_suffix(1);
	}
	return s;
}

bool starts_with_ignore_case(std::string_view s, std::string_view lower_prefix)
{
	if (s.size() < lower_prefix.size()) {
		return false;
	}
	for (size_t i = 0; i < lower_prefix.size(); ++i) {
		if (std::tolower(static_cast<unsigned char>(s[i])) != lower_prefix[i]) {
			return false;
		}
	}
	return true;
}

// Digits only. Anything above limit is reported as limit + 1, so nothing can overflow.
bool parse_content_length(std::string_view value, size_t limit, size_t &out)
{
	if (value.empty()) {
		return false;
	}
	out = 0;
	for (const char c : value) {
		if (c < '0' || c > '9') {
			return false;
		}
		if (out <= limit) {
			const size_t digit = static_cast<size_t>(c - '0');
			const bool over = out > limit / 10 || (out == limit / 10 && digit > limit % 10);
			out = over ? limit + 1 : out * 10 + digit;
		}
	}
	return true;
}

} // namespace

HttpFrame frame_http_request(std::string_view buffer, size_t max_bytes)
{
	HttpFrame frame;
	if (buffer.size() > max_bytes) {
		frame.result = HttpAssembleResult::TooLarge;
		return frame;
	}

	// The first empty line ends the headers (CRLF, or bare LF).
	const size_t crlf = buffer.find("\r\n\r\n");
	const size_t lf = buffer.find("\n\n");
	const bool use_crlf = crlf < lf;
	const size_t header_end = use_crlf ? crlf : lf;
	if (header_end == std::string_view::npos) {
		return frame;
	}
	const size_t body_start = header_end + (use_crlf ? 4 : 2);

	bool has_length = false;
	size_t content_length = 0;
	constexpr std::string_view kName = "content-length:";
	std::string_view headers = buffer.substr(0, header_end);
	while (!headers.empty()) {
		const size_t eol = headers.find('\n');
		const std::string_view line = trimmed(headers.substr(0, eol));
		headers.remove_prefix(eol == std::string_view::npos ? headers.size() : eol + 1);
		if (!starts_with_ignore_case(line, kName)) {
			continue;
		}
		if (!parse_content_length(trimmed(line.substr(kName.size())), max_bytes, content_length)) {
			frame.result = HttpAssembleResult::BadRequest;
			return frame;
		}
		has_length = true;
	}

	const size_t available = buffer.size() - body_start;
	if (!has_length) {
		// Without Content-Length the body is whatever followed the headers.
		content_length = available;
	} else if (content_length > max_bytes) {
		frame.result = HttpAssembleResult::TooLarge;
		return frame;
	} else if (available < content_length) {
		return frame;
	}

	frame.result = HttpAssembleResult::Complete;
	frame.body_offset = body_start;
	frame.body_length = content_length;
	frame.consumed = body_start + content_length;
	return frame;
}

} // namespace playtape::logic
