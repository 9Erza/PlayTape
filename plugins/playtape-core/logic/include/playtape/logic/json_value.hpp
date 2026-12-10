#pragma once

// T-09: small strict JSON reader for data that comes from outside (CS2 GSI, ffprobe, GitHub),
// without Qt. Read-only; accessors never fail, a missing or mistyped value gives the default.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace playtape::logic {

class JsonValue {
public:
	enum class Type { Null, Bool, Number, String, Array, Object };

	// Deeper documents are rejected (the parser is recursive).
	static constexpr int kMaxDepth = 128;

	// nullopt for anything that is not exactly one valid JSON value (a UTF-8 BOM is skipped).
	static std::optional<JsonValue> parse(std::string_view text);

	Type type() const { return type_; }
	bool is_object() const { return type_ == Type::Object; }

	// Object member (the last one wins for duplicate keys); null value when absent.
	const JsonValue &operator[](std::string_view key) const;
	// Array elements; empty for every other type.
	const std::vector<JsonValue> &elements() const;

	bool as_bool(bool fallback = false) const;
	double as_double(double fallback = 0.0) const;
	// fallback also for numbers with a fraction or outside the int range.
	int as_int(int fallback = 0) const;
	const std::string &as_string() const;

private:
	friend class JsonReader;

	Type type_ = Type::Null;
	bool bool_ = false;
	double number_ = 0.0;
	std::string string_;
	std::vector<std::string> keys_; // objects only, parallel to items_
	std::vector<JsonValue> items_;
};

} // namespace playtape::logic
