#pragma once

#include <string>
#include <string_view>

namespace playtape {

enum class LogLevel {
	Debug,
	Info,
	Warning,
	Error
};

class Logger {
public:
	static void init();
	static void log(LogLevel level, std::string_view msg);

	static void info(std::string_view msg);
	static void warning(std::string_view msg);
	static void error(std::string_view msg);
	static void debug(std::string_view msg);
};

} // namespace playtape
