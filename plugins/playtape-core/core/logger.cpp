#include "logger.hpp"

#include <obs-module.h>

namespace playtape {

void Logger::init()
{
	blog(LOG_INFO, "[playtape-core] Logger initialized.");
}

void Logger::log(LogLevel level, std::string_view msg)
{
	int obs_level = LOG_INFO;
	switch (level) {
	case LogLevel::Debug:
		obs_level = LOG_DEBUG;
		break;
	case LogLevel::Info:
		obs_level = LOG_INFO;
		break;
	case LogLevel::Warning:
		obs_level = LOG_WARNING;
		break;
	case LogLevel::Error:
		obs_level = LOG_ERROR;
		break;
	}

	blog(obs_level, "[playtape-core] %.*s", static_cast<int>(msg.size()), msg.data());
}

void Logger::info(std::string_view msg)
{
	log(LogLevel::Info, msg);
}

void Logger::warning(std::string_view msg)
{
	log(LogLevel::Warning, msg);
}

void Logger::error(std::string_view msg)
{
	log(LogLevel::Error, msg);
}

void Logger::debug(std::string_view msg)
{
	log(LogLevel::Debug, msg);
}

} // namespace playtape
