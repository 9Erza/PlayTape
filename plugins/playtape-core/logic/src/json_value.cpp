#include "playtape/logic/json_value.hpp"

#include <climits>
#include <cmath>
#include <cstdint>
#include <locale>
#include <sstream>

namespace playtape::logic {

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
	void skip_space()
	{
		while (pos_ < text_.size() &&
		       (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n')) {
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
		if (pos_ >= text_.size()) {
			return false;
		}
		switch (text_[pos_]) {
		case '{':
			return depth < JsonValue::kMaxDepth && read_object(out, depth + 1);
		case '[':
			return depth < JsonValue::kMaxDepth && read_array(out, depth + 1);
		case '"':
			out.type_ = JsonValue::Type::String;
			return read_string(out.string_);
		case 't':
			out.type_ = JsonValue::Type::Bool;
			out.bool_ = true;
			return consume_word("true");
		case 'f':
			out.type_ = JsonValue::Type::Bool;
			out.bool_ = false;
			return consume_word("false");
		case 'n':
			out.type_ = JsonValue::Type::Null;
			return consume_word("null");
		default:
			return read_number(out);
		}
	}

	bool read_object(JsonValue &out, int depth)
	{
		out.type_ = JsonValue::Type::Object;
		++pos_; // '{'
		skip_space();
		if (consume('}')) {
			return true;
		}
		for (;;) {
			skip_space();
			std::string key;
			if (pos_ >= text_.size() || text_[pos_] != '"' || !read_string(key)) {
				return false;
			}
			skip_space();
			JsonValue value;
			if (!consume(':') || !read_value(value, depth)) {
				return false;
			}
			out.keys_.push_back(std::move(key));
			out.items_.push_back(std::move(value));
			skip_space();
			if (consume('}')) {
				return true;
			}
			if (!consume(',')) {
				return false;
			}
		}
	}

	bool read_array(JsonValue &out, int depth)
	{
		out.type_ = JsonValue::Type::Array;
		++pos_; // '['
		skip_space();
		if (consume(']')) {
			return true;
		}
		for (;;) {
			JsonValue value;
			if (!read_value(value, depth)) {
				return false;
			}
			out.items_.push_back(std::move(value));
			skip_space();
			if (consume(']')) {
				return true;
			}
			if (!consume(',')) {
				return false;
			}
		}
	}

	bool read_hex4(uint32_t &out)
	{
		if (text_.size() - pos_ < 4) {
			return false;
		}
		out = 0;
		for (int i = 0; i < 4; ++i) {
			const char c = text_[pos_++];
			out <<= 4;
			if (c >= '0' && c <= '9') {
				out |= static_cast<uint32_t>(c - '0');
			} else if (c >= 'a' && c <= 'f') {
				out |= static_cast<uint32_t>(c - 'a' + 10);
			} else if (c >= 'A' && c <= 'F') {
				out |= static_cast<uint32_t>(c - 'A' + 10);
			} else {
				return false;
			}
		}
		return true;
	}

	static void append_utf8(std::string &out, uint32_t cp)
	{
		if (cp < 0x80) {
			out += static_cast<char>(cp);
		} else if (cp < 0x800) {
			out += static_cast<char>(0xC0 | (cp >> 6));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		} else if (cp < 0x10000) {
			out += static_cast<char>(0xE0 | (cp >> 12));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		} else {
			out += static_cast<char>(0xF0 | (cp >> 18));
			out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
	}

	bool read_escape(std::string &out)
	{
		if (pos_ >= text_.size()) {
			return false;
		}
		switch (text_[pos_++]) {
		case '"': out += '"'; return true;
		case '\\': out += '\\'; return true;
		case '/': out += '/'; return true;
		case 'b': out += '\b'; return true;
		case 'f': out += '\f'; return true;
		case 'n': out += '\n'; return true;
		case 'r': out += '\r'; return true;
		case 't': out += '\t'; return true;
		case 'u': break;
		default: return false;
		}

		uint32_t cp = 0;
		if (!read_hex4(cp)) {
			return false;
		}
		if (cp >= 0xD800 && cp <= 0xDBFF && text_.substr(pos_, 2) == "\\u") {
			const size_t before_low = pos_;
			pos_ += 2;
			uint32_t low = 0;
			if (!read_hex4(low)) {
				return false;
			}
			if (low >= 0xDC00 && low <= 0xDFFF) {
				cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
			} else {
				pos_ = before_low; // not a pair: read the second escape on its own
			}
		}
		if (cp >= 0xD800 && cp <= 0xDFFF) {
			cp = 0xFFFD; // lone surrogate
		}
		append_utf8(out, cp);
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
			if (static_cast<unsigned char>(c) < 0x20) {
				return false;
			}
			if (c != '\\') {
				out += c;
			} else if (!read_escape(out)) {
				return false;
			}
		}
		return false; // truncated
	}

	size_t skip_digits()
	{
		const size_t begin = pos_;
		while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
			++pos_;
		}
		return pos_ - begin;
	}

	bool read_number(JsonValue &out)
	{
		const size_t begin = pos_;
		consume('-');
		if (!consume('0') && skip_digits() == 0) {
			return false;
		}
		if (consume('.') && skip_digits() == 0) {
			return false;
		}
		if (consume('e') || consume('E')) {
			if (!consume('+')) {
				consume('-');
			}
			if (skip_digits() == 0) {
				return false;
			}
		}
		// Classic locale: the decimal separator never depends on the system language.
		std::istringstream stream{std::string(text_.substr(begin, pos_ - begin))};
		stream.imbue(std::locale::classic());
		double value = 0.0;
		if (!(stream >> value) || !std::isfinite(value)) {
			return false;
		}
		out.type_ = JsonValue::Type::Number;
		out.number_ = value;
		return true;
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
	if (type_ != Type::Number || number_ < INT_MIN || number_ > INT_MAX || number_ != std::trunc(number_)) {
		return fallback;
	}
	return static_cast<int>(number_);
}

const std::string &JsonValue::as_string() const
{
	static const std::string empty;
	return type_ == Type::String ? string_ : empty;
}

} // namespace playtape::logic
