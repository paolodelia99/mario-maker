#include <exception>
#include <string>
#include <raylib.h>
#include "../include/Constants.h"
#include "../include/Log.h"
#include "../include/Menu.h"

int main(int argc, char** argv) {
    Log::init();
    SetTraceLogCallback(raylibTraceLogCallback);
    SetTraceLogLevel(LOG_WARNING);

    const char* mapFilepath = DEFAULT_WORLD_MAP_PATH;

    if (argc == 2) {
        mapFilepath = argv[1];
    }

    Log::info("Process start: argc=%d map=%s raylib=%s",
              argc, mapFilepath ? mapFilepath : "<none>", RAYLIB_VERSION);

    int exitCode = 0;
    try {
        Menu menu(mapFilepath, 704, 416);

        menu.menuLoop();
    } catch (const std::string& e) {
        Log::error("Uncaught std::string exception: %s", e.c_str());
        exitCode = 1;
    } catch (const char* e) {
        Log::error("Uncaught const char* exception: %s", e ? e : "<null>");
        exitCode = 1;
    } catch (const std::exception& e) {
        Log::error("Uncaught std::exception: %s", e.what());
        exitCode = 1;
    } catch (...) {
        Log::error("Uncaught unknown exception");
        exitCode = 1;
    }

    Log::info("Process exit: code=%d", exitCode);
    Log::shutdown();
    return exitCode;
}
