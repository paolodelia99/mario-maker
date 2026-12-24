#ifndef MARIO_MAKER_LOG_H
#define MARIO_MAKER_LOG_H

#include <cstdarg>
#include <string>

class Log {
public:
    enum class Level { Debug, Info, Warn, Error };

    static void init();
    static bool consoleEnabled();
    static bool fileOpened();
    static void shutdown();
    static const std::string& filePath();

    static void debug(const char* fmt, ...);
    static void info(const char* fmt, ...);
    static void warn(const char* fmt, ...);
    static void error(const char* fmt, ...);
};

void raylibTraceLogCallback(int logLevel, const char* text, va_list args);

#endif //MARIO_MAKER_LOG_H
