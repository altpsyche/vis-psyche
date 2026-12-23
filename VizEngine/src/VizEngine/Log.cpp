#include "Log.h"

#include <spdlog/sinks/stdout_color_sinks.h>

namespace VizEngine
{
	std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
	std::shared_ptr<spdlog::logger> Log::s_ClientLogger;

	void Log::Init()
	{
		// Set global pattern: [timestamp] [logger] [level] message
		// %^...%$ applies color to the level
		spdlog::set_pattern("%^[%T] [%n] [%l]%$ %v");

		// Create core logger (for engine messages)
		s_CoreLogger = spdlog::stdout_color_mt("VizPsyche");
		s_CoreLogger->set_level(spdlog::level::trace);

		// Create client logger (for application messages)
		s_ClientLogger = spdlog::stdout_color_mt("Client");
		s_ClientLogger->set_level(spdlog::level::trace);
	}

	void Log::SetCoreLogLevel(LogLevel level)
	{
		s_CoreLogger->set_level(EnumToLogLevel(level));
	}

	void Log::SetClientLogLevel(LogLevel level)
	{
		s_ClientLogger->set_level(EnumToLogLevel(level));
	}

	spdlog::level::level_enum Log::EnumToLogLevel(LogLevel level)
	{
		switch (level)
		{
		case LogLevel::Trace: return spdlog::level::trace;
		case LogLevel::Debug: return spdlog::level::debug;
		case LogLevel::Info: return spdlog::level::info;
		case LogLevel::Warn: return spdlog::level::warn;
		case LogLevel::Error: return spdlog::level::err;
		case LogLevel::Critical: return spdlog::level::critical;
		case LogLevel::Off: return spdlog::level::off;
		default: return spdlog::level::info; // Default case
		}
	}
}
