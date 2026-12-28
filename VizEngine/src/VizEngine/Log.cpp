// VizEngine/src/VizEngine/Log.cpp

#include "Log.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include "spdlog/sinks/stdout_color_sinks.h"

namespace VizEngine
{
    // Static member definitions
    std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
    std::shared_ptr<spdlog::logger> Log::s_ClientLogger;

    void Log::Init(const std::filesystem::path& file, const std::vector<spdlog::sink_ptr>& more)
    {
        // Both loggers write to the same sinks: the console, and a file if we have a name (Chapter 54)
        std::vector<spdlog::sink_ptr> sinks;
        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());

        // [timestamp] [logger] [level] message
        // %^...%$ applies color to the level
        sinks[0]->set_pattern("%^[%T] [%n] [%l]%$ %v");

        std::string fileError;
        if (!file.empty())
        {
            try
            {
                // Every start begins a new file and keeps the two before it. So does a file of 5 MB
                // native(): the characters that the system uses for names, char or wchar_t
                sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>(file.native(), 5 * 1024 * 1024, 2, true));
                sinks[1]->set_pattern("[%Y-%m-%d %T.%e] [%n] [%l] %v");
            }
            catch (const spdlog::spdlog_ex& e)
            {
                fileError = e.what();
            }
        }

        sinks.insert(sinks.end(), more.begin(), more.end());  // Chapter 67b

        // "VizPsyche" for engine messages, "Client" for application messages
        s_CoreLogger = std::make_shared<spdlog::logger>("VizPsyche", sinks.begin(), sinks.end());
        s_ClientLogger = std::make_shared<spdlog::logger>("Client", sinks.begin(), sinks.end());

        for (const auto& logger : { s_CoreLogger, s_ClientLogger })
        {
#ifdef VP_DEBUG_BUILD
            logger->set_level(spdlog::level::trace);
#else
            logger->set_level(spdlog::level::info);
#endif
            // The last lines before a crash are the ones we need, so none may wait in memory
            logger->flush_on(spdlog::level::trace);
        }

        if (!fileError.empty())
            VP_CORE_WARN("No log file: {}", fileError);
    }

    spdlog::level::level_enum Log::EnumToLogLevel(LogLevel level)
    {
        switch (level)
        {
            case LogLevel::Trace:    return spdlog::level::trace;
            case LogLevel::Debug:    return spdlog::level::debug;
            case LogLevel::Info:     return spdlog::level::info;
            case LogLevel::Warn:     return spdlog::level::warn;
            case LogLevel::Error:    return spdlog::level::err;
            case LogLevel::Critical: return spdlog::level::critical;
            case LogLevel::Off:      return spdlog::level::off;
            default:                 return spdlog::level::info;
        }
    }

    void Log::SetCoreLogLevel(LogLevel level)
    {
        s_CoreLogger->set_level(EnumToLogLevel(level));
    }

    void Log::SetClientLogLevel(LogLevel level)
    {
        s_ClientLogger->set_level(EnumToLogLevel(level));
    }

}  // namespace VizEngine
