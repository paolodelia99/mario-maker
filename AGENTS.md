# AGENTS.md

Project guide for AI coding agents (Claude Code, Codex, and others). This is the
single source of truth; `CLAUDE.md` imports this file. Edit this file, not
`CLAUDE.md`.

## Project overview

Mario Maker clone built without a game engine: C++14, Raylib (window, input,
audio, 2D drawing), tmxlite for Tiled `.tmx` maps, and the header-only
redxdev/ECS (`include/ECS.h`). ~7.8k LOC. A headless GoogleTest suite covers
ECS, core components, and logic systems; there are still no graphics or render
tests, so verify rendering and gameplay changes by building and running the
game.

## Build and run

Prerequisites:

- CMake >= 3.16 and a C++14 compiler
- GoogleTest (e.g. 1.18 / system `/usr/lib/cmake/GTest`) for the default
  configure: `include(CTest)` sets `BUILD_TESTING` to `ON`, so
  `tests/CMakeLists.txt` runs `find_package(GTest REQUIRED)` by default. The
  game itself only needs CMake, a C++14 compiler, tmxlite, and Raylib.
- tmxlite installed system-wide (`find_package(TMXLITE REQUIRED)` via
  `cmake/modules/FindTMXLITE.cmake`; pass `-DTMXLITE_INCLUDE_DIR=...` and
  `-DTMXLITE_LIBRARIES=...` if it is not in a standard path)
- Raylib >= 3.5.0, or network access: CMake fetches and builds Raylib via
  `FetchContent` when it is not found locally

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
`./build/tests/mario_maker_tests --gtest_filter=...`. The test target compiles
as C++17 (the game stays C++14), runs headless and independent of the working
directory, and never calls `InitWindow`, `InitAudioDevice`, `LoadTexture`,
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
only), and an explicit list of logic systems: `TimerSystem`,
`AnimationSystem`, `IdsMapSystem`, `ScoreSystem`, `CameraSystem`, and
`PhysicSystem`.

Covered:

- ECS core behavior and event subscription/unsubscription (`ECS.h`,
  `Events.h`)
- Core components and spatial hash (`Components.h`)
- `TimerSystem`, `AnimationSystem`, `IdsMapSystem`, `ScoreSystem`,
  `CameraSystem`, and basic `PhysicSystem` movement/collision

Out of scope:

- `PlayerSystem` / `EnemySystem` AI and gameplay rules
- `GameMap` map/tileset loading
- Renderers, audio, `Game`, and `Menu`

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
- Quitting (`WindowShouldClose`) ends the game loop and returns to the menu.
  Reset/destroy/recreate support exists in `Game`, but restart is currently
  unreachable (the Enter handler is commented out in `Game::handleInput`).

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
  loads all textures once in its constructor, mapping `TextureId` to a hardcoded
  atlas `Rectangle` and to a `Texture2D`. There is no JSON/atlas metadata: each
  renderer defines its own atlas rects in its constructor, and a `TextureId`
  missing from a renderer is silently skipped.
- Source pixels are 16 px; normally drawn at 32 px (2x), with Mega forms at 4x.
  Negative source width/height flips the sprite.
- Draw order in `Game::render`: background -> all `TextureComponent + AABB`
  entities -> tile collision rects -> under-tile enemies -> objects -> map
  graphics/other tile entities -> over-tile enemies -> world text; HUD after
  `EndMode2D`. Because `TextureRenderer` draws every
  `TextureComponent + AABBComponent` entity, entities can be drawn multiple
  times and layering depends on order.
- To add a sprite: add a `TextureId` enum value, add its atlas rect in the
  owning renderer constructor before `loadTextures()`, then add a
  `TextureComponent(id)` when the entity is created.
- Asset paths are hardcoded relative to the working directory (`../assets/...`).
  Audio mappings are in `src/AudioManager.cpp`; font is
  `assets/fonts/SuperMario256.ttf`; tileset is `assets/tilesets/tiles-2.png`.

## Key invariants and gotchas

- Initialization order in `Game::initWorld` matters: map entities -> players ->
  camera -> ids maps -> system registration -> text entities -> music. The
  camera entity must exist before `CameraSystem::configure`, and `ScoreSystem`
  must register after the score/coin `TextComponent` entities exist or its cached
  pointers are null.
- `Game::handleInput` iterates every `CommandComponent` entity but uses
  hardcoded P1 key checks, so all players respond to P1 keys.
- `FlagSystem` enables and disables itself by mutating the world's system vector
  while it is being iterated; avoid similar runtime system-list mutation.
- Known rough edges (not intentional design): coins spawned from question blocks
  lack `SolidComponent`/`TileComponent`; `R_BULLET_BILL`/`BLUE_BULLET_BILL`
  cannon spawns are incomplete; `DeadComponent` is assigned but never read;
  `PIPE_TRAVERSAL` references a missing `assets/audio/sounds/smb_pipe.wav`;
  `Game`'s destructor leaks several renderers and `pMap_`.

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
