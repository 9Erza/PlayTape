#include "playtape/logic/json_value.hpp"

#include <climits>
#include <cmath>
#include <cstdint>
#include <locale>
#include <sstream>

namespace playtape::logic {

namespace {

int hex_digit(char c)
{
	const std::string_view digits = "0123456789abcdef";
	const char lower = (c >= 'A' && c <= 'F') ? static_cast<char>(c - 'A' + 'a') : c;
	const size_t value = digits.find(lower);
	return value == std::string_view::npos ? -1 : static_cast<int>(value);
}

bool is_high_surrogate(uint32_t cp)
{
	return cp >= 0xD800 && cp <= 0xDBFF;
}

bool is_low_surrogate(uint32_t cp)
{
	return cp >= 0xDC00 && cp <= 0xDFFF;
}

void append_utf8(std::string &out, uint32_t cp)
{
	const auto tail = [&out, cp](int shift) { out += static_cast<char>(0x80 | ((cp >> shift) & 0x3F)); };
	if (cp < 0x80) {
		out += static_cast<char>(cp);
	} else if (cp < 0x800) {
		out += static_cast<char>(0xC0 | (cp >> 6));
		tail(0);
	} else if (cp < 0x10000) {
		out += static_cast<char>(0xE0 | (cp >> 12));
		tail(6);
		tail(0);
	} else {
		out += static_cast<char>(0xF0 | (cp >> 18));
		tail(12);
		tail(6);
		tail(0);
	}
}

// Classic locale: the decimal separator never depends on the system language.
bool to_finite_double(std::string_view text, double &value)
{
	std::istringstream stream{std::string(text)};
	stream.imbue(std::locale::classic());
	return (stream >> value) && std::isfinite(value);
}

} // namespace

class JsonReader {
public:
	explicit JsonReader(std::string_view text) : text_(text) {}

	bool read_document(JsonValue &out)
	{
		if (text_.substr(0, 3) == "\xEF\xBB\xBF") {
			pos_ = 3;
		}
		if (!read_value(out, 0)) {
			return false;
		}
		skip_space();
		return pos_ == text_.size();
	}

private:
	// '\0' at the end; no rule accepts it.
	char peek() const { return pos_ < text_.size() ? text_[pos_] : '\0'; }

	void skip_space()
	{
		while (std::string_view(" \t\r\n").find(peek()) != std::string_view::npos && pos_ < text_.size()) {
			++pos_;
		}
	}

	bool consume(char c)
	{
		if (pos_ < text_.size() && text_[pos_] == c) {
			++pos_;
			return true;
		}
		return false;
	}

	bool consume_word(std::string_view word)
	{
		if (text_.substr(pos_, word.size()) != word) {
			return false;
		}
		pos_ += word.size();
		return true;
	}

	bool read_value(JsonValue &out, int depth)
	{
		skip_space();
		switch (peek()) {
		case '{':
		case '[':
			return depth < JsonValue::kMaxDepth && read_container(out, depth + 1);
		case '"':
			out.type_ = JsonValue::Type::String;
			return read_string(out.string_);
		case 't':
		case 'f':
			return read_bool(out);
		case 'n':
			out.type_ = JsonValue::Type::Null;
			return consume_word("null");
		default:
			return read_number(out);
		}
	}

	bool read_bool(JsonValue &out)
	{
		out.type_ = JsonValue::Type::Bool;
		out.bool_ = peek() == 't';
		return consume_word(out.bool_ ? "true" : "false");
	}

	bool read_container(JsonValue &out, int depth)
	{
		if (consume('{')) {
			out.type_ = JsonValue::Type::Object;
			return read_list('}', [&] { return read_member(out, depth); });
		}
		++pos_; // '['
		out.type_ = JsonValue::Type::Array;
		return read_list(']', [&] { return read_element(out, depth); });
	}

	// Comma-separated entries up to `close`; a trailing comma is rejected by read_entry.
	template<typename ReadEntry> bool read_list(char close, ReadEntry read_entry)
	{
		skip_space();
		if (consume(close)) {
			return true;
		}
		do {
			if (!read_entry()) {
				return false;
			}
			skip_space();
		} while (consume(','));
		return consume(close);
	}

	bool read_element(JsonValue &out, int depth)
	{
		JsonValue value;
		if (!read_value(value, depth)) {
			return false;
		}
		out.items_.push_back(std::move(value));
		return true;
	}

	bool read_member(JsonValue &out, int depth)
	{
		skip_space();
		std::string key;
		if (peek() != '"' || !read_string(key)) {
			return false;
		}
		skip_space();
		if (!consume(':') || !read_element(out, depth)) {
			return false;
		}
		out.keys_.push_back(std::move(key));
		return true;
	}

	bool read_hex4(uint32_t &out)
	{
		if (text_.size() - pos_ < 4) {
			return false;
		}
		out = 0;
		for (int i = 0; i < 4; ++i) {
			const int digit = hex_digit(text_[pos_++]);
			if (digit < 0) {
				return false;
			}
			out = (out << 4) | static_cast<uint32_t>(digit);
		}
		return true;
	}

	bool read_escape(std::string &out)
	{
		if (pos_ >= text_.size()) {
			return false;
		}
		const char code = text_[pos_++];
		if (code == 'u') {
			return read_unicode_escape(out);
		}
		const std::string_view codes = "\"\\/bfnrt";
		const std::string_view values = "\"\\/\b\f\n\r\t";
		const size_t index = codes.find(code);
		if (index == std::string_view::npos) {
			return false;
		}
		out += values[index];
		return true;
	}

	// Joins a following low surrogate; any other escape is left to be read on its own.
	bool join_surrogate_pair(uint32_t &cp)
	{
		if (!is_high_surrogate(cp) || text_.substr(pos_, 2) != "\\u") {
			return true;
		}
		const size_t before_low = pos_;
		pos_ += 2;
		uint32_t low = 0;
		if (!read_hex4(low)) {
			return false;
		}
		if (is_low_surrogate(low)) {
			cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
		} else {
			pos_ = before_low;
		}
		return true;
	}

	bool read_unicode_escape(std::string &out)
	{
		uint32_t cp = 0;
		if (!read_hex4(cp) || !join_surrogate_pair(cp)) {
			return false;
		}
		const bool lone_surrogate = is_high_surrogate(cp) || is_low_surrogate(cp);
		append_utf8(out, lone_surrogate ? 0xFFFD : cp);
		return true;
	}

	bool read_string(std::string &out)
	{
		++pos_; // opening quote
		out.clear();
		while (pos_ < text_.size()) {
			const char c = text_[pos_++];
			if (c == '"') {
				return true;
			}
			if (!read_character(c, out)) {
				return false;
			}
		}
		return false; // truncated
	}

	bool read_character(char c, std::string &out)
	{
		if (static_cast<unsigned char>(c) < 0x20) {
			return false;
		}
		if (c == '\\') {
			return read_escape(out);
		}
		out += c;
		return true;
	}

	bool skip_digits()
	{
		const size_t begin = pos_;
		while (peek() >= '0' && peek() <= '9') {
			++pos_;
		}
		return pos_ != begin;
	}

	bool skip_integer()
	{
		consume('-');
		return consume('0') || skip_digits();
	}

	bool skip_fraction() { return !consume('.') || skip_digits(); }

	bool skip_exponent()
	{
		if (!consume('e') && !consume('E')) {
			return true;
		}
		if (!consume('+')) {
			consume('-');
		}
		return skip_digits();
	}

	bool read_number(JsonValue &out)
	{
		const size_t begin = pos_;
		const bool shaped = skip_integer() && skip_fraction() && skip_exponent();
		if (!shaped) {
			return false;
		}
		out.type_ = JsonValue::Type::Number;
		return to_finite_double(text_.substr(begin, pos_ - begin), out.number_);
	}

	std::string_view text_;
	size_t pos_ = 0;
};

std::optional<JsonValue> JsonValue::parse(std::string_view text)
{
	JsonValue value;
	if (!JsonReader(text).read_document(value)) {
		return std::nullopt;
	}
	return value;
}

const JsonValue &JsonValue::operator[](std::string_view key) const
{
	static const JsonValue null_value;
	for (size_t i = keys_.size(); i > 0; --i) {
		if (keys_[i - 1] == key) {
			return items_[i - 1];
		}
	}
	return null_value;
}

const std::vector<JsonValue> &JsonValue::elements() const
{
	static const std::vector<JsonValue> empty;
	return type_ == Type::Array ? items_ : empty;
}

bool JsonValue::as_bool(bool fallback) const
{
	return type_ == Type::Bool ? bool_ : fallback;
}

double JsonValue::as_double(double fallback) const
{
	return type_ == Type::Number ? number_ : fallback;
}

int JsonValue::as_int(int fallback) const
{
	if (type_ != Type::Number) {
		return fallback;
	}
	const bool in_range = number_ >= INT_MIN && number_ <= INT_MAX;
	const bool whole = number_ == std::trunc(number_);
	return in_range && whole ? static_cast<int>(number_) : fallback;
}

const std::string &JsonValue::as_string() const
{
	static const std::string empty;
	return type_ == Type::String ? string_ : empty;
}

} // namespace playtape::logic
