#include "../include/Log.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <exception>
#include <raylib.h>

namespace {

constexpr const char* LOG_RELATIVE_PATH = "../.agents/logs/mario_maker.log";
constexpr size_t LINE_CAPACITY = 4096;

FILE* file_ = nullptr;
bool console_ = false;
std::string filePath_;
std::chrono::steady_clock::time_point startTime_;

const char* levelName(Log::Level level) {
    switch (level) {
        case Log::Level::Debug: return "DEBUG";
        case Log::Level::Info:  return "INFO";
        case Log::Level::Warn:  return "WARN";
        case Log::Level::Error: return "ERROR";
    }
    return "INFO";
}

void writeFormatted(Log::Level level, const char* fmt, va_list args) {
    if (!fmt) return;

    const double elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - startTime_).count();
    char line[LINE_CAPACITY];
    int prefix = std::snprintf(line, sizeof(line), "[%.2f] [%s] ",
                               elapsed, levelName(level));
    if (prefix < 0) return;
    if (static_cast<size_t>(prefix) >= sizeof(line)) prefix = sizeof(line) - 1;

    std::vsnprintf(line + prefix, sizeof(line) - static_cast<size_t>(prefix), fmt, args);

    if (file_) {
        std::fputs(line, file_);
        std::fputc('\n', file_);
        std::fflush(file_);
    }
    if (console_ || !file_) {
        std::fputs(line, stderr);
        std::fputc('\n', stderr);
        std::fflush(stderr);
    }
}

void writeLine(Log::Level level, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeFormatted(level, fmt, args);
    va_end(args);
}

std::string localWallClock() {
    std::time_t now = std::time(nullptr);
    std::tm* local = std::localtime(&now);
    char buf[64];
    if (!local || std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", local) == 0) {
        return "unknown";
    }
    return std::string(buf);
}

} // namespace

void Log::init() {
    startTime_ = std::chrono::steady_clock::now();
    const char* env = std::getenv("MARIO_MAKER_LOG");
    console_ = env != nullptr && std::strcmp(env, "1") == 0;

    const std::filesystem::path target(LOG_RELATIVE_PATH);
    filePath_.clear();
    file_ = nullptr;
    std::string initError;
    try {
        std::error_code ec;
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            initError = ec.message();
        } else {
            file_ = std::fopen(target.string().c_str(), "w");
            if (!file_) initError = std::strerror(errno);
        }
    } catch (const std::exception& e) {
        initError = e.what();
    } catch (...) {
        initError = "unknown error";
    }

    if (file_) {
        filePath_ = target.string();
    } else {
        std::fprintf(stderr, "[Log] WARN: cannot open log file %s (%s); mirroring session log to stderr\n",
                     target.string().c_str(), initError.c_str());
        std::fflush(stderr);
    }

    writeLine(Level::Info, "Session header: time=%s path=%s consoleMirror=%d",
              localWallClock().c_str(),
              filePath_.empty() ? target.string().c_str() : filePath_.c_str(),
              console_ ? 1 : 0);
}

bool Log::consoleEnabled() {
    return console_;
}

bool Log::fileOpened() {
    return file_ != nullptr;
}

void Log::shutdown() {
    if (file_) {
        std::fclose(file_);
        file_ = nullptr;
    }
    filePath_.clear();
    console_ = false;
}

const std::string& Log::filePath() {
    static const std::string empty;
    return file_ ? filePath_ : empty;
}

void Log::debug(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeFormatted(Level::Debug, fmt, args);
    va_end(args);
}

void Log::info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeFormatted(Level::Info, fmt, args);
    va_end(args);
}

void Log::warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeFormatted(Level::Warn, fmt, args);
    va_end(args);
}

void Log::error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeFormatted(Level::Error, fmt, args);
    va_end(args);
}

void raylibTraceLogCallback(int logLevel, const char* text, va_list args) {
    if (logLevel < LOG_WARNING || !text) return;
    // Only format/copy the message here: never call Raylib from inside its trace callback.
    writeFormatted(logLevel == LOG_WARNING ? Log::Level::Warn : Log::Level::Error,
                   text, args);
}
