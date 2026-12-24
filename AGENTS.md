# AGENTS.md

Project guide for AI coding agents (Claude Code, Codex, and others). This is the
single source of truth; `CLAUDE.md` imports this file. Edit this file, not
`CLAUDE.md`.

## Project overview

Mario Maker clone built without a game engine: C++17, Raylib 6.2 (window,
input, audio, 2D drawing), tmxlite for Tiled `.tmx` maps, and the header-only
redxdev/ECS (`include/ECS.h`). ~8.1k LOC. A headless GoogleTest suite covers
ECS, core components, and logic systems; there are still no graphics or render
tests, so verify rendering and gameplay changes by building and running the
game.

## Build and run

Prerequisites:

- CMake >= 3.22 and a C++17 compiler (`CMAKE_CXX_STANDARD 17`,
  `CMAKE_CXX_STANDARD_REQUIRED ON`)
- GoogleTest (e.g. 1.18 / system `/usr/lib/cmake/GTest`) for the default
  configure: `include(CTest)` sets `BUILD_TESTING` to `ON`, so
  `tests/CMakeLists.txt` runs `find_package(GTest REQUIRED)` by default. The
  game itself only needs CMake, a C++17 compiler, tmxlite, and Raylib.
- tmxlite installed system-wide (`find_package(TMXLITE REQUIRED)` via
  `cmake/modules/FindTMXLITE.cmake`; pass `-DTMXLITE_INCLUDE_DIR=...` and
  `-DTMXLITE_LIBRARIES=...` if it is not in a standard path)
- Raylib 6.2 (`find_package(raylib 6.2 QUIET)`), or network access: CMake
  fetches the pinned `6.2` tag via `FetchContent` when it is not found locally

Because `include(CTest)` defaults `BUILD_TESTING` to `ON`, a plain configure
also configures the tests and requires GoogleTest. For a game-only build pass
`-DBUILD_TESTING=OFF`. From the repository root:

```bash
cmake -S . -B build -DBUILD_TESTING=OFF   # game-only; skips tests and GoogleTest
cmake --build build -j                   # produces build/mario_maker
```

Run from the build directory. All asset paths are hardcoded as `../assets/...`
relative to the working directory, and the map argument is also resolved
relative to the working directory:

```bash
./mario_maker ../assets/maps/playground_world.tmx
```

Other available maps: `../assets/maps/map_1.tmx`.

### Run tests

The root `CMakeLists.txt` calls `include(CTest)`, so `BUILD_TESTING` defaults
to `ON`; the headless tests use GoogleTest (`find_package(GTest REQUIRED)`),
so GoogleTest must be installed for a default configure to succeed. Use
`cmake -S . -B build -DBUILD_TESTING=OFF` for a game-only build. From the
repository root:

```bash
cmake -S . -B build -DBUILD_TESTING=ON \
  -DTMXLITE_INCLUDE_DIR=... -DTMXLITE_LIBRARIES=...   # omit if tmxlite is in standard paths
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Run a single test with `ctest --test-dir build -R <regex>` or
`./build/tests/mario_maker_tests --gtest_filter=...`. Both the game and the test target compile
as C++17; the tests run headless and independent of the working
directory, and never call `InitWindow`, `InitAudioDevice`, `LoadTexture`,
`LoadSound`, or `LoadMusicStream`.

Notes:

- No linter or formatter are configured.
- CMake uses `file(GLOB ...)` over `src/*.cpp`, `src/systems/*.cpp`, and
  `src/renderers/*.cpp`. Re-run `cmake` after adding or removing source files.
- Controls: P1 arrows + `LeftShift` (sprint) + `Z` (fireball); P2 `WASD` + `F`.
  The second player is disabled at compile time via `SECOND_PLAYER = false` in
  `include/Constants.h`.

## Tests

The headless test target `mario_maker_tests` lives in `tests/` and is built
only when `BUILD_TESTING=ON`. It links `GTest::gtest_main`, Raylib (pure math
only), and an explicit list of sources: `TimerSystem`, `AnimationSystem`,
`IdsMapSystem`, `ScoreSystem`, `CameraSystem`, `PhysicSystem`, `TileSystem`,
`EnemySystem`, `FlagSystem`, `GameMap.cpp`, and `Log.cpp`. Test sources are
`test_ecs_core.cpp`, `test_components.cpp`, `test_spatial_map.cpp`,
`test_ecs_events.cpp`, `test_timer_animation.cpp`, `test_score.cpp`,
`test_camera.cpp`, `test_physic.cpp`, `test_game_map.cpp`,
`test_enemy_kill.cpp`, and `test_tiles.cpp` (`TestWorld.h` provides
`WorldScope`).

Covered:

- ECS core behavior and event subscription/unsubscription (`ECS.h`,
  `Events.h`), including multiple-inheritance `unsubscribeAll` and
  system-list mutation during `tick`
- Core components and spatial hash (`Components.h`)
- `TimerSystem`, `AnimationSystem`, `IdsMapSystem`, `ScoreSystem`,
  `CameraSystem`, and `PhysicSystem` movement/collision/tag edge cases
- `TileSystem` question-block spawned coins, `EnemySystem` kill/transform
  rules, and `FlagSystem` null-safety/teardown
- `GameMap` headless unit tests only: non-copyability, unloaded ctor/dtor and
  idempotent `unloadTextures`, and missing-key `getTexture` lookup — no map
  load, so no GPU texture creation (`Log.cpp` is linked for the logging calls
  in these sources)

Out of scope:

- `PlayerSystem` AI and gameplay rules
- `GameMap::loadMap` map/tileset loading (needs GPU textures)
- Renderers, audio, `Game`, and `Menu`

## Useful scripts

Agent utility scripts are indexed in [`scripts/README.md`](scripts/README.md). Use
[`scripts/play_game.py`](scripts/play_game.py) for headless gameplay verification and
screenshots through a private Xvfb (no desktop input); see `scripts/README.md` for
prerequisites, action grammar, and timing rules.

## Commit policy (required)

Every commit in this repository follows the `/commit-policy` standard:
[Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/)
with a required 2–3 line description and one `Assisted-by` trailer. The policy
is defined by the `commit-policy` skill (`~/.claude/skills/commit-policy/SKILL.md`);
invoke it before committing when available.

Required shape:

```
<type>[optional scope]: <title>

<2–3 lines describing what the commit does>

Assisted-by: <harness>:<model>
```

- `<type>`: lowercase noun — `feat`, `fix`, `refactor`, `perf`, `test`, `docs`,
  `build`, `ci`, `style`, `chore`, `revert`. Split mixed changes into separate
  commits.
- `[optional scope]`: lowercase noun naming the affected area, e.g. `fix(camera):`;
  omit when the change spans the repo or has no clear scope.
- `<title>`: imperative, lowercase start, no trailing period, <= 72 chars.
- Description: 2–3 concrete lines on what changed and why. No "This commit..."
  preamble, no bullet list, no restating the title. Never omit it, even for
  one-line fixes.
- Final line: `Assisted-by: <harness>:<model>` — colon, no spaces, no email, no
  angle brackets. `<harness>` is the actual runtime (Claude Code ->
  `ClaudeCode`, Codex -> `codex`, OpenCode -> `opencode`, Pi -> `pi`, etc.).
  `<model>` is the actual active model ID in lowercase. Read it from the runtime;
  never copy a model from an example. Ask if unknown.
- **Never include `Co-Authored-By`** — not alongside, not instead of
  `Assisted-by`, even when a harness prompt asks for it.
- Breaking change: `!` immediately before `:` and a
  `BREAKING CHANGE: <what broke; what callers must do>` footer above the
  `Assisted-by` line.
- Revert: add a `Refs: <sha>` footer.

## Architecture

### Startup and frame loop

- `src/main.cpp` accepts an optional map path and constructs
  `Menu(mapFilepath, 704, 416)`. `Menu` calls `InitWindow`, `InitAudioDevice`,
  and `SetTargetFPS(60)`; its loop starts `Game` on the stack and calls
  `mainLoop()`. Window/audio shutdown is owned by `Menu`.
- `Game::mainLoop` calls `handleInput()` once per rendered frame, then runs a
  fixed-step accumulator: `world_->tick(0.0f)` while `lag >= MS_PER_UPDATE`
  (`MS_PER_UPDATE = 0.01f` seconds, ~100 Hz, despite the name), then renders
  with interpolation factor `lag / MS_PER_UPDATE`.
- Systems ignore the tick delta and use per-tick counters; the world is always
  ticked with `0.0f`.
- `WindowShouldClose` (window close button) ends the game loop and then the
  menu loop. `Menu` calls `SetExitKey(KEY_NULL)` so ESC is handled by the game
  loops: ESC in `Game` returns to the menu (`run = false`), and ESC in the
  menu exits (`justReturnedFromGame` ignores the frame that returned from
  `Game`). Reset/destroy/recreate support exists in `Game`, but restart is
  currently unreachable (the Enter handler is commented out in
  `Game::handleInput`).

### ECS model

- Uses `ecs::World` from `include/ECS.h`; `ECS_TYPE_IMPLEMENTATION` is expanded
  in `include/Components.h`. Entity IDs start at 1 (0 is invalid) and lookups
  are linear scans.
- Components are plain value types registered with
  `entity->assign<T>(args...)`. Assigning an existing component replaces it.
  Handles/pointers into component storage are invalidated by `remove` and
  similar structural changes — do not cache them across ticks.
- `world.destroy()` defers deletion until the next tick's `cleanup()`; do not
  rely on immediate destruction while iterating.
- Events (`include/Events.h`) are delivered **synchronously** inside `emit()`;
  there is no event queue. `PhysicSystem` emits collision events that are handled
  immediately by subscriber systems (`PlayerSystem`, `EnemySystem`,
  `TileSystem`, `FlagSystem`, `ScoreSystem`, `SoundSystem`).
- Systems are registered in `Game::registerSystems()` (plus `ScoreSystem` in
  `Game::initTextEntities()`). Tick order equals registration order: Camera,
  Player, Enemy, Animation, IdsMap, Physic, Tile, Timer, Flag (initially
  disabled; it enables itself on a pole event and is then appended to the end),
  Sound, Score.

### Collision and gameplay systems

- There is no collision layer/mask bitfield. Collision identity comes from
  component tags: `SolidComponent`, `KineticComponent`, `TileComponent`,
  `ObjectComponent`, `EnemyComponent`, `PlayerComponent`,
  `CollectibleComponent`, `FrozenComponent`.
- `PhysicSystem` applies gravity, kinetic-kinetic collisions via a spatial hash,
  static tile collisions, and writes directional tags
  (`Top/Bottom/Left/RightCollisionComponent`) on both entities. Consumers
  (`PlayerSystem`, `EnemySystem`, `TileSystem`) read and clear those tags on the
  following tick.
- `PlayerSystem` runs **before** `PhysicSystem`, so jump/ground checks use
  collision tags produced by the previous physics tick.
- `IdsMapSystem` rebuilds the kinetic spatial hash every tick (skipping
  `FrozenComponent` entities). The static map ID map is built once in
  `Game::initIdsMap()` from `TileComponent + SolidComponent` entities and is not
  updated for tiles spawned at runtime (breakables explicitly clear their entry).
  Non-tile objects are handled by a separate player-vs-object loop in
  `PhysicSystem`.
- Enemies are defined by `Enemy::Type` in `include/Components.h` plus per-enemy
  components, dispatched through `switch` statements in `EnemySystem`,
  `PhysicSystem`, `TileSystem`, the string mapping in `GameMap::setEnemyType`,
  and a renderer mapping. Adding an enemy touches all of these.
- Collectibles use `Collectible::Type`, question-block bool flags in
  `Components.h`, map property parsing in `GameMap`, spawners in `TileSystem`,
  and eat/collect switches in the player and enemy systems.
- End-of-level flow: `PhysicSystem` emits `CollisionWithFinalPoleEvent`;
  `FlagSystem` enables itself, freezes NPCs, lowers the flag, walks the player to
  the castle, then disables itself.

### Map pipeline

- Maps are Tiled `.tmx` files in `assets/maps/` (`map_1.tmx`,
  `playground_world.tmx`), parsed into ECS entities by `GameMap::loadMap()`.
- Tile layers `background` and `graphics` are render-only. Object layers become
  entities, with the layer name selecting behavior: `ground`, `pipes`, `bricks`,
  `question_block`, `square_brick`, `enemies`, `objects`. Spawn position comes
  from map properties `spawn_mario_x` / `spawn_mario_y` (tile coordinates
  multiplied by 32).
- Coordinates are world pixels, origin top-left, y grows downward. Object AABBs
  take TMX coordinates multiplied by 2 and rounded to `GAME_TILE_SIZE` (32 px);
  source tiles are `TILE_SIZE` (16 px). See `README.md` for the full list of
  layer properties and enemy/object types.

### Rendering and assets

- Renderers live in `include/renderers/` and `src/renderers/`. Base `Renderer`
  owns **one** `Texture2D` atlas per renderer, loaded once by `loadAtlas()`
  from the renderer's tileset path with `TEXTURE_FILTER_POINT`. Each subclass
  populates `texturePositions_` (`TextureId` -> hardcoded source `Rectangle`)
  in its constructor before calling `loadAtlas()`; there is no JSON/atlas
  metadata, and a `TextureId` missing from a renderer is silently skipped.
- All sprite drawing goes through `DrawTexturePro` with source rectangles into
  that atlas (`drawAtlasCell`, `renderEntityTexture`, `render2XEntityTexture`,
  `renderRotationEntity`). Negative source width/height flips the sprite; the
  partial-source framing algebra (including 2X big-enemy crop, 2x normal / 4x
  Mega scale, and `#ifdef DEBUG` red outlines) is preserved. Source pixels are
  16 px; normally drawn at 32 px (2x), with Mega forms at 4x.
- To add a sprite: add a `TextureId` enum value in
  `include/renderers/TextureId.h`, add its atlas `Rectangle` in the owning
  renderer constructor before `loadAtlas()`, then add a
  `TextureComponent(id)` when the entity is created.
- `MapRenderer` bakes static map layers into chunked `RenderTexture2D` caches:
  `buildStaticCaches(ECS::World*)` is called in `Game::initWorld()` after
  `initIdsMap()` and before `registerSystems()`. Chunks are 1024x1024 px
  (32x32 tiles at `GAME_TILE_SIZE` 32 px), with partial edge chunks sized to
  the map's pixel dimensions; separate `backgroundChunks_` and
  `graphicsChunks_` arrays are filtered with `TEXTURE_FILTER_POINT`.
  `renderBackground()` blits the background chunks and `render()` blits the
  graphics chunks before `renderOtherEntities()`. Blitting uses
  `DrawTextureRec` with a negative source height (`{0, 0, width, -height}`) to
  undo the vertical flip of render textures.
- Static-graphics predicate: for a nonzero `graphicsLayer[i][j]` id, look up
  the entity id in `IdsMapComponent`. Cells without a valid entity (`entId < 0`,
  missing entity, or entity lacking `AABBComponent`/`SolidComponent`/`TileComponent`)
  are background decoration (clouds, hills, bushes) and are baked into the
  background chunk over the background tile so they stay behind entities.
  Valid entities are baked into the graphics cache only if they do **not** have
  `TextureComponent`; dynamic cells (e.g. question blocks, bricks) stay on the
  `renderOtherEntities()` pass over `TextureComponent + TileComponent +
  AABBComponent` entities.
- `buildStaticCaches()` starts by unloading existing chunks, logs an error and
  throws `std::runtime_error` if `IdsMapComponent` is missing or any
  `LoadRenderTexture` is invalid (`IsRenderTextureValid`), unloading all chunks
  before failing. `MapRenderer`'s destructor also unloads both chunk vectors;
  re-entering `initWorld()` rebuilds the caches cleanly.
- Draw order in `Game::render`: background chunks -> all
  `TextureComponent + AABB` entities -> tile collision rects -> under-tile
  enemies -> objects -> graphics chunks + dynamic map tiles -> over-tile
  enemies -> world text; HUD after `EndMode2D`. Because `TextureRenderer`
  draws every `TextureComponent + AABBComponent` entity, entities can be drawn
  multiple times and layering depends on order.
- Asset paths are hardcoded relative to the working directory (`../assets/...`).
  Audio mappings are in `src/AudioManager.cpp`; font is
  `assets/fonts/SuperMario256.ttf`; tileset is `assets/tilesets/tiles-2.png`.

### Session debug log

- `include/Log.h` / `src/Log.cpp` provide `Log::init()`, `Log::shutdown()`,
  `Log::debug/info/warn/error(fmt, ...)` and query helpers
  (`consoleEnabled()`, `fileOpened()`, `filePath()`). `main()` calls
  `Log::init()` first, then installs `raylibTraceLogCallback` via
  `SetTraceLogCallback` with `SetTraceLogLevel(LOG_WARNING)`.
- File logging is **always on**: `../.agents/logs/mario_maker.log` relative to
  the working directory (parent dirs created, file truncated at start of each
  run, gitignored). Each line is prefixed `[<elapsed seconds>] [LEVEL]`.
  Screen mirroring is off by default and enabled only when
  `MARIO_MAKER_LOG=1` (unset, empty, or `0` = file only). If the log file
  cannot be created/opened, `Log::init()` warns once on stderr and mirrors all
  lines there instead; logging never crashes the game.
- `raylibTraceLogCallback` forwards Raylib warnings/errors (`>= LOG_WARNING`)
  into the same log without calling back into Raylib (non-recursive). High
  signal events are logged at startup, map load, world init, atlas load,
  static cache build, flag sequence, and exceptions; `Game::mainLoop` emits a
  heartbeat at least every 5 s (`fps`, `frameTime`, camera and player
  position) plus a `Game loop exit` summary (`frames`, `avgFps`), followed by
  `Process exit`. There is no per-frame log spam.
- When verifying or debugging a run, inspect `../.agents/logs/mario_maker.log`
  relative to the directory you launched from (e.g. `build/`), or set
  `MARIO_MAKER_LOG=1` if you want live terminal output.

## Key invariants and gotchas

- Initialization order in `Game::initWorld` matters: map entities -> players ->
  camera -> ids maps -> static caches (`mapRenderer->buildStaticCaches(world_)`)
  -> system registration -> text entities -> music. The camera entity must exist
  before `CameraSystem::configure`, `IdsMapComponent` must exist before static
  caches are built, and `ScoreSystem` must register after the score/coin
  `TextComponent` entities exist or its cached pointers are null.
- `Game::handleInput` iterates every `CommandComponent` entity but uses
  hardcoded P1 key checks, so all players respond to P1 keys.
- `FlagSystem` enables and disables itself by mutating the world's system vector
  while it is being iterated; avoid similar runtime system-list mutation.
- Known rough edges (not intentional design): `R_BULLET_BILL`/`BLUE_BULLET_BILL`
  cannon spawns are incomplete; `DeadComponent` is assigned but never read;
  `PIPE_TRAVERSAL` maps to a missing `assets/audio/sounds/smb_pipe.wav`, which
  `AudioManager` skips cleanly with a startup warning.

## Exploration workflow for agents

For broad questions about the codebase, fan out parallel read-only Explore
subagents by subsystem rather than reading everything sequentially:

1. Core runtime: `src/main.cpp`, `Game`, `Menu`, `ECS.h`, `Components.h`,
   `Events.h`, `Constants.h`, `AudioManager`.
2. Systems: `include/systems/*` and `src/systems/*` for behavior, collision, and
   event flow.
3. Rendering and assets: `include/renderers/*`, `src/renderers/*`, `assets/`,
   `TextureId.h`, map rendering and texture loading.
4. Build and tooling: `CMakeLists.txt`, `cmake/modules/`, run instructions.

Combine their summarized findings instead of pasting whole files into context.
