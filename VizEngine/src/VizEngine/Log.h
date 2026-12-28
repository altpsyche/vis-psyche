// VizEngine/src/VizEngine/Log.h
// Chapter 5: Logging System — VP_INFO/VP_WARN/VP_ERROR macros via spdlog, core and client loggers.
// Chapter 54: Debug and Release Builds — log file, assertions follow VP_DEBUG_BUILD.
// Chapter 55: Projects and Paths — the log file can be in any folder.
// Chapter 67b: The Editor Program — a program can add a place of its own for the messages.

#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "Core.h"
#include "spdlog/spdlog.h"

namespace VizEngine
{
    class VizEngine_API Log
    {
    public:
        /// @brief Log level enum (abstracts spdlog types)
        enum class LogLevel
        {
            Trace, Debug, Info, Warn, Error, Critical, Off
        };

        /// @brief Initialize the logging system. Call once at startup.
        /// @param file Also write to this file (Chapter 54). Without a name there is only the console.
        /// @param more Other places that get each message, such as a panel (Chapter 67b).
        static void Init(const std::filesystem::path& file = {}, const std::vector<spdlog::sink_ptr>& more = {});

        /// @brief Set log level for core (engine) logger.
        static void SetCoreLogLevel(LogLevel level);

        /// @brief Set log level for client (application) logger.
        static void SetClientLogLevel(LogLevel level);

        /// @brief Get the core logger instance.
        inline static std::shared_ptr<spdlog::logger>& GetCoreLogger() { return s_CoreLogger; }

        /// @brief Get the client logger instance.
        inline static std::shared_ptr<spdlog::logger>& GetClientLogger() { return s_ClientLogger; }

    private:
        static spdlog::level::level_enum EnumToLogLevel(LogLevel level);
        static std::shared_ptr<spdlog::logger> s_CoreLogger;
        static std::shared_ptr<spdlog::logger> s_ClientLogger;
    };

}  // namespace VizEngine

// =============================================================================
// Logging Macros - Core (Engine)
// =============================================================================
#define VP_CORE_TRACE(...)    ::VizEngine::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define VP_CORE_INFO(...)     ::VizEngine::Log::GetCoreLogger()->info(__VA_ARGS__)
#define VP_CORE_WARN(...)     ::VizEngine::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define VP_CORE_ERROR(...)    ::VizEngine::Log::GetCoreLogger()->error(__VA_ARGS__)
#define VP_CORE_CRITICAL(...) ::VizEngine::Log::GetCoreLogger()->critical(__VA_ARGS__)

// =============================================================================
// Logging Macros - Client (Application)
// =============================================================================
#define VP_TRACE(...)    ::VizEngine::Log::GetClientLogger()->trace(__VA_ARGS__)
#define VP_INFO(...)     ::VizEngine::Log::GetClientLogger()->info(__VA_ARGS__)
#define VP_WARN(...)     ::VizEngine::Log::GetClientLogger()->warn(__VA_ARGS__)
#define VP_ERROR(...)    ::VizEngine::Log::GetClientLogger()->error(__VA_ARGS__)
#define VP_CRITICAL(...) ::VizEngine::Log::GetClientLogger()->critical(__VA_ARGS__)

// =============================================================================
// Cross-Platform Debug Break
// =============================================================================
#if defined(_MSC_VER)
    #define VP_DEBUG_BREAK() __debugbreak()
#elif defined(__clang__) || defined(__GNUC__)
    #define VP_DEBUG_BREAK() __builtin_trap()
#else
    #include <cstdlib>
    #define VP_DEBUG_BREAK() std::abort()
#endif

// =============================================================================
// Assertion Macros (Debug-only, stripped in release builds)
// =============================================================================
#ifndef VP_DEBUG_BUILD
    #define VP_CORE_ASSERT(condition, ...)
    #define VP_ASSERT(condition, ...)
#else
    #define VP_CORE_ASSERT(condition, ...) \
        do { \
            if (!(condition)) { \
                VP_CORE_ERROR("Check failed: {}" __VA_OPT__(" - {}"), #condition __VA_OPT__(,) __VA_ARGS__); \
                VP_DEBUG_BREAK(); \
            } \
        } while (0)

    #define VP_ASSERT(condition, ...) \
        do { \
            if (!(condition)) { \
                VP_ERROR("Check failed: {}" __VA_OPT__(" - {}"), #condition __VA_OPT__(,) __VA_ARGS__); \
                VP_DEBUG_BREAK(); \
            } \
        } while (0)
#endif
