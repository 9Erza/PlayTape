#include "logger.hpp"
#include "diagnostics_service.hpp"

#include <obs-module.h>

namespace playtape {

void Logger::init()
{
	blog(LOG_INFO, "[playtape-core] Logger initialized.");
	core::DiagnosticsService::instance().initialize();
}

void Logger::log(LogLevel level, std::string_view msg)
{
	int obs_level = LOG_INFO;
	core::DiagnosticLevel diag_level = core::DiagnosticLevel::Info;

	switch (level) {
	case LogLevel::Debug:
		obs_level = LOG_DEBUG;
		diag_level = core::DiagnosticLevel::Debug;
		break;
	case LogLevel::Info:
		obs_level = LOG_INFO;
		diag_level = core::DiagnosticLevel::Info;
		break;
	case LogLevel::Warning:
		obs_level = LOG_WARNING;
		diag_level = core::DiagnosticLevel::Warning;
		break;
	case LogLevel::Error:
		obs_level = LOG_ERROR;
		diag_level = core::DiagnosticLevel::Error;
		break;
	}

	blog(obs_level, "[playtape-core] %.*s", static_cast<int>(msg.size()), msg.data());

	if (core::DiagnosticsService::instance().is_initialized() || core::DiagnosticsService::instance().is_test_mode()) {
		core::DiagnosticsService::instance().log(diag_level, "Core", "Log", msg);
	}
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
