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

## 2026-12-24 — Final configuration: pinned Raylib 6.2 and C++17

`CMakeLists.txt` now requires CMake >= 3.22, sets `CMAKE_CXX_STANDARD 17` with
`CMAKE_CXX_STANDARD_REQUIRED ON`, and pins Raylib to `6.2` in both
`find_package(raylib 6.2 QUIET)` and the `FetchContent` tag archive
(`https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz`). C++17 is
needed for `std::filesystem` in the session log, and Raylib 6.2 provides
`IsTextureValid` / `IsRenderTextureValid` used by the atlas and static cache
code.

Configured and built from a fresh directory (same GCC 16.2.1 / CMake 4.5.1
environment and `/tmp/mm-deps` tmxlite 1.4.5 prefix as above):

```bash
rm -rf /tmp/mm-build-raylib62
cmake -S . -B /tmp/mm-build-raylib62 -DCMAKE_BUILD_TYPE=Debug \
  -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
cmake --build /tmp/mm-build-raylib62 -j"$(nproc)"
```

Result: configure succeeded, `FetchContent` downloaded and built Raylib 6.2,
`CMakeFiles/mario_maker.dir/flags.make` contains `-g -std=gnu++17`, and the
fetched `_deps/raylib-src/src/raylib.h` defines `RAYLIB_VERSION "6.2"`.
Build exited 0 with **0 warnings and 0 errors**, producing
`/tmp/mm-build-raylib62/mario_maker` (13 MB debug build); this held both at the
CMake pin and after the atlas renderer, chunked map caches, and `Log.cpp` were
added. Note that `grep -m1 RAYLIB_VERSION` matches `RAYLIB_VERSION_MAJOR 6`
first; use `grep -F '#define RAYLIB_VERSION  "6.2"'` to check the pinned string.

A temporary CPU-side `Game::render()` proxy (`renderCpu`, reverted; no probe code
committed) measured about an 83% drop on `map_1.tmx` (2.70 -> 0.45 ms/frame) and
76% on `playground_world.tmx` (1.06 -> 0.25 ms/frame), while `BeginDrawing`..
`EndDrawing` (`drawCpu`) stayed roughly flat because `EndDrawing()` present/swap
dominates under software OpenGL. Both stayed at a steady 60 FPS (capped by
`SetTargetFPS`, Mesa `llvmpipe` on Xvfb); the old baseline was Raylib 6.5-dev /
C++14, so these are approximate observations, not hardware GPU timings.

## 2026-12-24 — Scope B bugfix sweep final verification

Clean builds and test runs on branch `fix/confirmed-bug-sweep` from `be3efdb`
(same GCC 16.2.1 / CMake 4.5.1 environment, `/tmp/mm-deps` tmxlite 1.4.5
prefix, CMake-fetched Raylib 6.2, C++17):

```bash
cmake -S . -B /tmp/mm-bugfix-final-debug -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON \
  -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
cmake --build /tmp/mm-bugfix-final-debug -j"$(nproc)"
(cd /tmp && env -u DISPLAY -u WAYLAND_DISPLAY \
  ctest --test-dir /tmp/mm-bugfix-final-debug --output-on-failure)

cmake -S . -B /tmp/mm-bugfix-final-release -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF \
  -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
cmake --build /tmp/mm-bugfix-final-release -j"$(nproc)"

cmake -S . -B /tmp/mm-bugfix-asan-final -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address" \
  -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
cmake --build /tmp/mm-bugfix-asan-final -j"$(nproc)"
(cd /tmp && env -u DISPLAY -u WAYLAND_DISPLAY ASAN_OPTIONS=detect_leaks=0 \
  /tmp/mm-bugfix-asan-final/tests/mario_maker_tests)
```

Results (counts updated after the final review fix wave; see below):

- Clean Debug (`BUILD_TESTING=ON`): build exit 0, **0 compiler warnings** in
  the build log (`grep -c 'warning:'` = 0), producing `mario_maker` and
  `mario_maker_tests`. Headless `ctest` from `/tmp`: **74/74 passed** (100%).
- Clean Release (`BUILD_TESTING=OFF`): build exit 0, **0 compiler warnings**
  (`grep -c 'warning:'` = 0). The earlier `GameMap` `malloc` /
  `-Wstringop-overflow` warning is gone (no diagnostic for `GameMap` in the
  log). CMake configure still emits the pre-existing
  `FetchContent_Populate` developer deprecation warning for Raylib; that is
  not a compiler warning.
- ASan Debug (`/tmp/mm-bugfix-asan-final`): build exit 0, 0 warnings; the
  headless ASan test binary ran 74 tests from 15 suites, all passed, exit 0,
  **0 AddressSanitizer errors** (`ASAN_OPTIONS=detect_leaks=0`).
- Python `unittest` for the gameplay helper script:
  `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest -v scripts/test_play_game.py`
  -> **9/9 passed**.
- ASan Xvfb gameplay probe (`scripts/play_game.py`, private auto-picked
  display, `/tmp/mm-bugfix-asan-final/mario_maker`, `map_1.tmx`,
  `ASAN_OPTIONS=detect_leaks=0`): driver exit 0, screenshot rendered, and
  `game-session.log` has **0 AddressSanitizer errors** (no
  `ERROR: AddressSanitizer`, `heap-use-after-free`, or
  `heap-buffer-overflow`). Missing `smb_pipe.wav` is skipped with a single
  `Log::warn` at startup. Under Debug+ASan the software-GL frame time grew to
  seconds (fixed 10 ms ticks plus ASan overhead), so `play_game.py` ended the
  child with its signal fallback instead of the ESC path; no sanitizer
  diagnostics were emitted.

### Final review fix wave re-verification

Final whole-branch review found that enemy animations whose current texture
was not `textures[0]` held the old sprite for `duration + 1` ticks after the
`counter{0}` change. Fixed in `EnemySystem` with a file-local
`assignEnemyAnimation` helper that seeds
`TextureComponent::textureId_ = textures.front()` after every enemy animation
assignment (shell kick, Tartosso death/revival and old-animation restore,
Goomba/Goombrat children, mushroom transform). Four headless regression tests
were added in `tests/test_enemy_kill.cpp` (shell kick and Tartosso jump-kill:
immediate frame zero and the `duration + 1` tick hold before frame one),
raising the suite from 70 to 74 tests. Counts above were re-run at the
fix-wave HEAD:

```bash
cmake --build /tmp/mm-bugfix-build -j"$(nproc)"
(cd /tmp && env -u DISPLAY -u WAYLAND_DISPLAY \
  ctest --test-dir /tmp/mm-bugfix-build --output-on-failure)
cmake --build /tmp/mm-bugfix-final-release -j"$(nproc)"
cmake --build /tmp/mm-bugfix-asan-final --target mario_maker_tests -j"$(nproc)"
(cd /tmp && env -u DISPLAY -u WAYLAND_DISPLAY ASAN_OPTIONS=detect_leaks=0 \
  /tmp/mm-bugfix-asan-final/tests/mario_maker_tests)
```

- Debug full build (`/tmp/mm-bugfix-build`, incremental): exit 0, 0 compiler
  warnings; `ctest` from `/tmp`: **74/74 passed**.
- Release (`/tmp/mm-bugfix-final-release`, incremental `EnemySystem.cpp` +
  link): exit 0, 0 compiler warnings.
- ASan (`/tmp/mm-bugfix-asan-final`, rebuilt `mario_maker_tests`): exit 0, 0
  warnings; **74 tests from 15 suites, all passed**, 0 AddressSanitizer errors
  (`ASAN_OPTIONS=detect_leaks=0`).
- Python `unittest` (9/9) and the ASan Xvfb gameplay probe above were run at
  `b24543c` before the fix wave and were not repeated after the
  `EnemySystem` animation-seeding change.
