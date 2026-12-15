#pragma once

#include <iostream>
#include <format>
#include <chrono>

// #define Log(...) std::cout << std::format(__VA_ARGS__) << '\n';

#include <vector>
#include <spdlog/spdlog.h>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <filesystem>
#include <Windows.h>
#include <cwctype>
#include <cstdlib>
#include <string>
#include "RebootConfig.h"

#define ENABLE_SPD_LOG

static inline std::vector<spdlog::sink_ptr> sinks;

enum ELogLevel : uint8_t
{
    Trace,
    Debug,
    Info,
    Warning,
    Error,
    Critical,
    Disabled,
    All = Trace
};

inline void MakeLogger(const std::string& LoggerName)
{
    auto logger = std::make_shared<spdlog::logger>(LoggerName, sinks.begin(), sinks.end());
    spdlog::register_logger(logger);

    logger->set_level(spdlog::level::level_enum::info);
    logger->flush_on(spdlog::level::level_enum::warn); // flushing every info line (file and console) cost about 2 ms each under Wine; a timer flushes the rest
}

// -PORT=<n>: the UDP port players connect to (default 7777; on these engine versions the beacon takes the one below it). Lets a second server run next to one
// on 7777, e.g. a bots-only test while the backend runs real matches (the backend only sends players to whoever holds its game port). With a port other
// than 7777 the log is reboot_<port>.log, so two servers of the same build do not write into one file. Read from the command line once.
inline int RebootGamePort()
{
    static int Port = []
    {
        if (const wchar_t* Text = RebootConfig::CommandArg(L"-port="))
        {
            const int Value = _wtoi(Text);

            if (Value > 1 && Value < 65536)
                return Value;
        }

        return 7777;
    }();

    return Port;
}

inline void InitLogger()
{
    // FreeConsole();
    // AttachConsole(ATTACH_PARENT_PROCESS);

    FILE* stream = nullptr;

    bool bStopFortniteOutput = false;

    if (bStopFortniteOutput)
    {
        AllocConsole();

        freopen_s(&stream, "in.txt", "r", stdin);
        freopen_s(&stream, "out.txt", "w+", stdout);
        freopen_s(&stream, "err.txt", "w", stderr);
    }

    SetConsoleTitleA("Project Reboot 3.0");
    
#ifdef ENABLE_SPD_LOG

    std::string logName = RebootGamePort() == 7777 ? "reboot.log" : "reboot_" + std::to_string(RebootGamePort()) + ".log"; // GenerateLogFileName();

    auto& ConsoleSink = sinks.emplace_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
    ConsoleSink->set_pattern("[%D-%T] %n: %^%v%$");
    ConsoleSink->set_level(spdlog::level::level_enum::warn); // the console is slow under Wine; everything is in reboot.log anyway
    sinks.emplace_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(logName, true))->set_pattern("[%D-%T] %n: %l: %v");

    MakeLogger("LogTeams");
    MakeLogger("LogMemory");
    MakeLogger("LogFinder");
    MakeLogger("LogInit");
    MakeLogger("LogNet");
    MakeLogger("LogDev");
    MakeLogger("LogPlayer");
    MakeLogger("LogLoot");
    MakeLogger("LogMinigame");
    MakeLogger("LogLoading");
    MakeLogger("LogHook");
    MakeLogger("LogAbilities");
    MakeLogger("LogEvent");
    MakeLogger("LogPlaylist");
    MakeLogger("LogGame");
    MakeLogger("LogAI");
    MakeLogger("LogInteraction");
    MakeLogger("LogCreative");
    MakeLogger("LogZone");
    MakeLogger("LogReplication");
    MakeLogger("LogMutator");
    MakeLogger("LogVehicles");
    MakeLogger("LogUI");
    MakeLogger("LogBots");
    MakeLogger("LogCosmetics");
    MakeLogger("LogMatchmaker");
    MakeLogger("LogRebooting");
    MakeLogger("LogObjectViewer");
    MakeLogger("LogLateGame");

    spdlog::flush_every(std::chrono::seconds(1));
#endif
}

#ifdef ENABLE_SPD_LOG
#define LOG_DEBUG(loggerName, ...)                                            \
    if (spdlog::get(#loggerName))          \
        spdlog::get(#loggerName)->debug(std::format(__VA_ARGS__));
#define LOG_INFO(loggerName, ...)                                            \
    if (spdlog::get(#loggerName))         \
        spdlog::get(#loggerName)->info(std::format(__VA_ARGS__));
#define LOG_WARN(loggerName, ...)                                            \
    if (spdlog::get(#loggerName))         \
        spdlog::get(#loggerName)->warn(std::format(__VA_ARGS__));
#define LOG_ERROR(loggerName, ...)                                            \
    if (spdlog::get(#loggerName))          \
        spdlog::get(#loggerName)->error(std::format(__VA_ARGS__));
#define LOG_FATAL(loggerName, ...)                                               \
    if (spdlog::get(#loggerName))             \
        spdlog::get(#loggerName)->critical(std::format(__VA_ARGS__));
#else
#pragma warning( disable : 4390 ) // cuz then it will produce if (blahblah) ;
#define LOG_DEBUG(loggerName, ...)
#define LOG_INFO(loggerName, ...)
#define LOG_WARN(loggerName, ...)
#define LOG_ERROR(loggerName, ...)
#define LOG_FATAL(loggerName, ...)
#endif

#if 0
#define DEBUG_LOG_INFO(loggerName, ...)                                            \
    if (spdlog::get(#loggerName))         \
        spdlog::get(#loggerName)->info(std::format(__VA_ARGS__));
#else
#define DEBUG_LOG_INFO(loggerName, ...)           
#endif

// Startup timing: Timing::Begin() at the start of Main(), Timing::Mark("...") at each milestone.
// Each line shows the time since the previous mark and since Begin(), which makes the scan / hook /
// map-load split visible in reboot.log instead of having to infer it from unrelated timestamps.
namespace Timing
{
    inline std::chrono::steady_clock::time_point Start;
    inline std::chrono::steady_clock::time_point Prev;

    inline void Begin()
    {
        Start = Prev = std::chrono::steady_clock::now();
    }

    inline void Mark(const char* What)
    {
        const auto Now = std::chrono::steady_clock::now();
        LOG_INFO(LogInit, "Startup: {} (+{:.3f}s, total {:.3f}s)", What,
            std::chrono::duration<double>(Now - Prev).count(),
            std::chrono::duration<double>(Now - Start).count());
        Prev = Now;
    }
}