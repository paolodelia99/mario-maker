# Compilation notes

Log of build attempts, with focus on compiler/dependency compatibility.

## 2026-12-24 — GCC 16.2.1, CMake 4.5.1, Linux (Omarchy/Arch)

### Environment

- `cmake` 4.5.1, `g++` 16.2.1, `clang++` 23.1.5, `make`, `ninja`
- X11, OpenGL, and ALSA development headers present
- Raylib and tmxlite not installed system-wide
- The Arch `extra` repository has `raylib 6.2-1`, but `tmxlite` is not packaged

### Attempt 1 — plain configure (failed)

```bash
cmake -S . -B /tmp/mm-build-plain -DCMAKE_BUILD_TYPE=Debug
```

Result: configure failed.

```
CMake Error at /usr/share/cmake/Modules/FindPackageHandleStandardArgs.cmake:290:
  Could NOT find TMXLITE (missing: TMXLITE_LIBRARIES TMXLITE_INCLUDE_DIR)
```

tmxlite is a hard requirement in `CMakeLists.txt`
(`find_package(TMXLITE REQUIRED)`). Raylib is not installed either, but the
CMake script downloads and builds it via `FetchContent` when it is missing, so
it does not block configure.

### Attempt 2 — local tmxlite, C++14 (project default, success)

tmxlite was built from source (github.com/fallahn/tmxlite, commit `f326490`,
version 1.4.5) and installed to a temporary prefix:

```bash
git clone --depth 1 https://github.com/fallahn/tmxlite.git /tmp/tmxlite-src
cmake -S /tmp/tmxlite-src/tmxlite -B /tmp/tmxlite-src/build \
  -DCMAKE_INSTALL_PREFIX=/tmp/mm-deps -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/tmxlite-src/build -j"$(nproc)"
cmake --install /tmp/tmxlite-src/build
```

Then the game was configured and built with the project's default C++14:

```bash
cmake -S . -B /tmp/mm-build-cxx14 -DCMAKE_BUILD_TYPE=Debug \
  -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
cmake --build /tmp/mm-build-cxx14 -j"$(nproc)"
```

Raylib `6.5-dev` was fetched and built automatically by the existing
`FetchContent` block. Result: configure and build succeeded, 0 warnings,
0 errors; `mario_maker` binary produced (13 MB debug build).

### Attempt 3 — newer C++ standards (success)

`CMakeLists.txt` hardcodes `set(CMAKE_CXX_STANDARD 14)`, so passing
`-DCMAKE_CXX_STANDARD=17` (or `20`) on the command line has no effect. To test
newer standards, line 4 was temporarily changed to each standard in turn and
restored afterward (the file is unchanged in git). Compiler flags confirmed via
`flags.make` (`-std=gnu++17`, `-std=gnu++20`, `-std=gnu++23`).

| Standard | Configure | Build | Warnings | Errors |
|----------|-----------|-------|----------|--------|
| C++14 (default) | OK | OK | 0 | 0 |
| C++17 | OK | OK | 0 | 0 |
| C++20 | OK | OK | 1 | 0 |
| C++23 | OK | OK | 1 | 0 |

The single C++20/C++23 warning is the same in both:

```
src/systems/FlagSystem.cpp:78:13: warning: implicit capture of 'this' via '[=]'
is deprecated in C++20 [-Wdeprecated]
```

The code is otherwise compatible with C++17, C++20, and C++23. If raising the
project standard later, replace the `[=]` lambda capture in
`FlagSystem.cpp:78`. To make the standard overridable from CMake, guard the
assignment in `CMakeLists.txt`, e.g. `if(NOT DEFINED CMAKE_CXX_STANDARD)`.

### Assets and runtime notes

- Assets are not needed to compile. All asset files referenced from code exist
  except `assets/audio/sounds/smb_pipe.wav`, mapped to `PIPE_TRAVERSAL` in
  `src/AudioManager.cpp`. The game does not fail to compile or link without
  it, but Raylib's `LoadSound` will fail at runtime if that sound is loaded.
- Maps (`assets/maps/map_1.tmx`, `assets/maps/playground_world.tmx`)
  reference `../tilesets/tiles-2.png`, which exists. Fonts and tilesets used by
  renderers are present.
- Asset paths are resolved as `../assets/...` relative to the working
  directory, so the game must be run from a directory whose parent contains
  `assets/` (normally `build/`).
- tmxlite was installed to `/tmp/mm-deps`; it is linked as a shared library.
  A clean machine needs tmxlite installed system-wide (or the same
  `-DTMXLITE_*` overrides) before configuring.
- The binary was not launched as part of these compile checks.
