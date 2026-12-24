# GPU rendering: atlas batching and static map cache — design

Date: 2026-12-24
Status: draft for approval

## Intent and why

The game should feel smoother with less per-frame work on the CPU. Rendering
currently uses Raylib's OpenGL 3.3 backend, which already runs on the GPU, so
the goal is not to introduce a new graphics API but to stop wasting both CPU
and GPU time inside Raylib.

Two concrete costs exist today:

1. `Renderer::loadTextures()` (`include/renderers/Renderer.h`) loads the full
   tileset image again for every sprite, crops and resizes it, and uploads a
   separate `Texture2D` per `TextureId`. Drawing many sprites switches
   textures constantly, flushing Raylib's `rlgl` batch on every switch.
2. `MapRenderer::drawGraphicsLayer()` (`src/renderers/MapRenderer.cpp`) walks
   the entire tile grid on every frame for both the background and graphics
   layers, performs a linear `world->getById()` lookup per graphics cell, and
   draws every tile individually. The map itself does not change.

The chosen approach (B) fixes the sprite batching first, then bakes the static
map into GPU render textures so the map is drawn once and blitted cheaply.

## Goals

- Draw all sprites from each renderer's existing tileset through a single
  atlas texture per renderer, so consecutive same-atlas draws batch in Raylib.
- Stop walking the full map grid each frame. Render the static background and
  static graphics tiles once into GPU render textures and blit them per frame.
- Preserve the current visual output, draw order, camera behavior, debug
  overlays, and gameplay behavior.
- Upgrade the Raylib dependency baseline to pinned v6.2 (latest stable,
  C++17-compatible) and build as C++17.
- Keep using only the existing libraries: Raylib, tmxlite, redxdev/ECS.
- Add an opt-in, on-demand session debug log so agents and developers can
  verify a change by inspecting a run without affecting normal play.

## Non-goals

- No Vulkan backend, custom engine renderer, shaders, instancing, or new
  third-party dependency.
- No changes to gameplay systems, ECS component layout, physics, input, audio,
  map format, or asset files.
- No refactor of `GameMap`'s per-tile texture loading (those textures are still
  used when baking the cache).
- No text/font rendering changes (`TextRenderer` already uses one font atlas).
- No new permanent UI or benchmark framework; only the session debug log
  described below is added.

## Anti-goals

- A change that makes a tile or entity visibly stale after it changes state
  (question blocks, broken bricks, bouncing tiles, spawned entities).
- A cache that cannot be rebuilt when the world is recreated.
- Relying on a single full-map texture larger than common OpenGL limits.
- Churn beyond the renderers and the minimal `Game` wiring needed to build the
  cache at the right time.

## Constraints

- Project standard becomes C++17 (currently C++14); builds were verified
  through C++23 on GCC 16.2.1 (see `docs/compilation.md`).
- Raylib v6.2 requires CMake >= 3.22 and has no Vulkan backend; its desktop
  build uses OpenGL 3.3 and `rlgl`. The current `CMakeLists.txt` declares a
  3.5.0 minimum and fetches Raylib `master.tar.gz` (which resolved to
  6.5-dev), so the dependency is unpinned.
- The v6.2 cheat sheet is dumped locally under the gitignored `.agents/docs/`
  directory for reference.
- Asset paths are relative to the working directory (`../assets/...`).
- No automated tests exist; verification is by running and compiling the game
  on both maps (`assets/maps/map_1.tmx`, `assets/maps/playground_world.tmx`).
- `map_1.tmx` is 135x28 tiles = 4320x896 px, which exceeds a 4096 px texture
  limit on some GPUs; caches must be split into chunks.

## Approaches considered

- **A — Atlas + batching only.** Replace per-sprite textures with one atlas
  per renderer and source rectangles. Low risk, improves every entity, but
  leaves the per-frame map grid scan and per-tile map drawing in place.
- **B — A + static map cache (chosen).** Adds chunked offline render textures
  for the background and static graphics layers, dynamic map tiles continue
  through the existing per-frame entity pass. Largest CPU win while staying
  inside Raylib.
- **C — Vulkan / custom GPU renderer.** Rejected: huge replacement of the
  rendering layer for a 704x416 pixel game, no visible benefit over OpenGL 3.3
  for a few hundred quads, and worse portability/complexity.

## Design

### 0. Dependency baseline: pinned Raylib 6.2 and C++17

- Change `CMakeLists.txt` to require CMake 3.22 (Raylib 6.2's minimum),
  require Raylib 6.2 from `find_package` if a system install exists, and otherwise
  fetch the pinned `6.2` release tag archive instead of `master.tar.gz`.
  Optionally set `URL_HASH` for the archive so the download is reproducible.
- Raise the project standard to C++17 (`CMAKE_CXX_STANDARD 17`,
  `CMAKE_CXX_STANDARD_REQUIRED ON`).
- v6.2 new-method review:
  - `IsRenderTextureValid()` and `IsTextureValid()` are used to validate the
    atlas and cache render-texture objects after loading/building, in place of
    checking raw ids.
  - `LoadRenderTextureEx(width, height, format)` exists; keep the default RGBA8
    format. Raylib still attaches a depth renderbuffer, so a different color
    format brings no worthwhile saving for these caches.
  - `DrawMeshInstanced()` and custom `Mesh`/`Material` exist for the 3D model
    path. They could submit many sprites in one instanced draw, but require
    custom vertex/shader/material plumbing for a 2D game and add more code than
    Raylib's existing `rlgl` render batch, which already batches consecutive
    same-texture quads. Do not use them here.
  - `rlDrawRenderBatchActive()` remains available for a forced flush if needed;
    the atlas approach should let the default batch flush naturally.
  - Raylib 6.2 has no higher-level 2D sprite-atlas or batching API beyond
    `DrawTexturePro`/`DrawTextureRec` + the automatic `rlgl` batch, so the
    chosen design is unchanged.
  - `FLAG_VSYNC_HINT` and HiDPI config flags exist, but frame pacing and
    rendering resolution are outside this change.

The later compile of the baseline fetched 6.5-dev already succeeded; pinning to
6.2 keeps the API surface used here stable and documented by the dumped
cheat sheet.

### 1. One atlas texture per renderer

Changes in `include/renderers/Renderer.h` and its subclasses
(`TextureRenderer`, `EnemiesRenderer`, `ObjectRenderer`, `MapRenderer`):

- Replace the `std::unordered_map<TextureId, Texture2D> textures_` map and the
  per-sprite crop/resize loading with one `Texture2D` atlas loaded once from
  the renderer's existing `filepath_`.
- Keep `texturePositions_` as the mapping from `TextureId` to its source
  rectangle in the tileset, but store `Rectangle` values instead of
  heap-allocated `Rectangle*` (removing the leak).
- Set the atlas filter to `TEXTURE_FILTER_POINT` so source pixels scale
  cleanly without blurring.
- Subclass constructors keep declaring their existing source rectangles and
  replace the final `loadTextures()` call with one atlas-load call.
- Draw helpers (`renderEntityTexture`, `render2XEntityTexture`,
  `renderRotationEntity`) take the source rectangle from the atlas and draw to
  the same destination rectangles as today using `DrawTexturePro` (or
  equivalent). **Preservation call:** reproduce the current on-screen framing
  exactly, including the legacy pre-scaled crop behavior. Today each sprite
  source rectangle was resized by a fixed factor (2x, or 4x for Mega IDs) and
  the draw helpers used `dstRect.width/height` (or half in
  `render2XEntityTexture`) as source dimensions in those *pre-scaled* texture
  pixels, so some sprites may show only part of their atlas cell. With an
  un-scaled atlas, derive the atlas source rect as the legacy source size
  divided by that pre-scale factor and draw it into the same destination via
  `DrawTexturePro`; do not switch to uniform source-to-dest scaling, which
  would newly reveal or stretch parts of thwomp, piranha, big tartosso, or
  similar sprites. Also preserve:
  - 2x scale for normal sprites and 4x for Mega forms.
  - horizontal/vertical flip behavior.
  - the 2X "big enemy" quarter-source behavior of `render2XEntityTexture`.
  - silently skipping a `TextureId` that is not present in that renderer's
    map (same as today).
  - the rotation helper's current no-op behavior and the `DEBUG` outlines.
- Add a virtual destructor to `Renderer` that unloads the atlas once; remove
  per-subclass texture unload loops. A renderer's destructor must not unload
  the atlas twice.
- Do not change which renderer owns which `TextureId`; draw order in
  `Game::render()` and filtering in the renderers stay identical.

`GameMap` keeps its per-Tile-ID `Texture2D` table for now. Those textures are
only drawn while baking the cache (see below), so they no longer cause
per-frame switches.

### 2. Chunked static map caches

In `MapRenderer`:

- Build two sets of chunked `RenderTexture2D` caches:
  - **Background cache:** every non-zero tile from `backgroundLayer_`, drawn
    once at its world position (`i * 32, j * 32`).
  - **Static graphics cache:** every non-zero tile from `graphicsLayer_` that
    does not correspond to a dynamic entity, drawn once from the same raw tile
    texture the current grid pass uses.
- **Static graphics bake predicate (preservation call).** Match today's grid
  pass exactly: for a non-zero `graphicsLayer_` cell `(i, j)`, the static
  cache bakes the raw map tile texture only when the static `IdsMapComponent`
  lookup yields an entity that has `AABBComponent`, `SolidComponent`, and
  `TileComponent`, and does **not** have `TextureComponent`. Cells with no
  entity, or whose entity fails those component checks, are currently skipped
  and must stay skipped — on `playground_world.tmx` some graphics tiles
  belong to no entity or to object/enemy entities and are not drawn today;
  baking them would reveal new tiles. A cell is dynamic when that entity has a
  `TextureComponent` (currently bricks and question blocks; any future
  texture-bearing map tile is covered automatically). Dynamic cells are
  excluded from the static cache because
  `MapRenderer::renderOtherEntities` already draws every entity with
  `TextureComponent + TileComponent + AABBComponent` each frame, including
  their animation, bounce, and destruction. The background cache is still a
  pure tile-grid bake (every non-zero background tile is drawn today).
- **Chunk size:** fixed-size chunks aligned to the tile grid, 1024x1024 px
  (32x32 tiles), only as many chunks as needed to cover the map. This keeps
  each render texture well under 4096 px and bounds memory for both 135x28 and
  110x13 maps. Each cache is independent so the background cache can be drawn
  at the start of the frame and the static graphics cache at its existing
  later draw stage.
- **Build timing:** expose `MapRenderer` initialization that takes the
  `ECS::World*` and builds the caches. `Game::initWorld()` calls it after
  `initIdsMap()` (the ids map must exist) and before the game loop starts.
  Rebuild it when `initWorld()` runs again (the restart path recreates the
  world), unloading any previous cache textures first. Background chunk
  contents depend only on the map; graphics chunk contents depend on the ids
  map/entity lookups, so they are built together at this point.
- **Rendering:** inside the active `Camera2D`, `renderBackground()` draws the
  background chunks at world origin; the graphics stage draws the static
  graphics chunks in place of the per-cell grid scan and per-tile entity
  lookup. All chunks may be drawn each frame (there are only a handful; the
  GPU clips off-screen fragments), or intersecting chunks may be chosen if
  trivial. `renderOtherEntities()` and its place in the draw order stay
  unchanged.
- **Pixel correctness:** use point filtering for cache textures; handle
  Raylib render-texture vertical orientation correctly when blitting (verify
  against the raw map); keep positions aligned to the 32 px tile grid so the
  baked image lines up exactly with dynamic tiles and collision boxes.
- **Memory/lifecycle:** unload all cache render textures in `MapRenderer`'s
  destructor (alongside the existing map texture unload) and before rebuilding.
  Keep the existing `GameMap` ownership behavior unchanged.

Currently bricks and question blocks are drawn twice per frame (once in the
graphics grid pass, once in `renderOtherEntities`); excluding dynamic cells
from the cache removes the grid-pass draw without changing the final image or
draw order. This should be verified visually.

### 3. Opt-in session debug log

Add a small `Log` module (`include/Log.h`, `src/Log.cpp`) enabled only when the
`MARIO_MAKER_LOG` environment variable is set:

- Activation:
  - unset, empty, or `0`: logging disabled. Do not open/create any file or
    directory, do not install a Raylib trace callback, and change nothing about
    normal play (default Raylib output stays as today).
  - `1`: enable logging to the default path `../.agents/logs/mario_maker.log`
    relative to the working directory (same convention as assets).
  - Any other non-empty value: treat as the log file path (relative to cwd or
    absolute) so agents can direct verification logs elsewhere.
- Agents enable it only for verification runs, e.g.
  `MARIO_MAKER_LOG=1 ./mario_maker ../assets/maps/map_1.tmx`.
- When enabled: create parent directories if missing; truncate per run. If the
  file cannot be opened, continue logging to stderr only and never crash the
  game. `.agents/` is already gitignored.
- Each line includes a timestamp and level (DEBUG/INFO/WARN/ERROR). Flush each
  line so a crash keeps the tail. Single-threaded code only; no secrets.
- When enabled, forward Raylib trace levels WARNING and above to this log
  (set Raylib's trace level to WARNING); ignore lower levels to keep noise
  down. Do not call Raylib functions inside the trace callback. When logging
  is disabled, leave Raylib's trace setup untouched.
- Log high-signal events, not per-frame spam:
  - process start/exit, CLI map argument, Raylib version, caught exceptions;
  - menu start and game start/return;
  - map load success/failure (path, dimensions) and world init stages;
  - atlas load validity per renderer, static cache chunk/tile counts, skipped
    dynamic/invisible cells, and cache build failures;
  - game major transitions (restart requested, end-of-level/flag sequence
    start/end);
  - a heartbeat at most every 5 seconds with elapsed time, FPS, frame time,
    and camera/player position;
  - session summary on loop exit: elapsed time, frames drawn, average FPS.
- The logger must not alter gameplay or rendering, and must keep overhead
  negligible (event logs plus a cheap heartbeat check).

## What is left to the builder

- Exact helper signatures/names, chunk container structure, and atlas source
  rectangle math; keep the existing renderer public methods and call sites
  stable where reasonable.
- Whether chunk visibility culling is worth adding (likely unnecessary for the
  current two maps).
- How to represent a failed render-texture creation and whether a minimal
  per-frame fallback is needed; OpenGL 3.3 provides framebuffers, so a cache
  failure should be exceptional.
- Any small cleanup strictly required by the change (for example removing the
  now-unused `returnTexturesIt()`), while avoiding unrelated refactoring.

## Verification

- Rebuild with CMake using pinned Raylib 6.2 and C++17 (update
  `docs/compilation.md` with the results), and confirm newer standards still
  compile if useful.
- Run both maps and visually compare against the pre-change build:
  - background and tile alignment while the camera scrolls; no seams, flipping,
    or filtered/blurry pixels;
  - sprites, flips, Mega forms, big enemies, and rotated/no-op sprites;
  - bricks breaking, question blocks bouncing/animating/disabling and spawning
    coins/mushrooms; spawned entities above/below tiles;
  - enemies, HUD/text, debug collision overlay (`-DDEBUG` build if used), and
    the flag/end-of-level sequence.
- Inspect the session log after enabled runs: startup, atlas and cache lines,
  heartbeat cadence, exit summary, Raylib warnings, log directory creation,
  custom `MARIO_MAKER_LOG` path, and graceful behavior when the log file is
  unwritable. Run once with logging disabled and confirm no log/directory is
  created and the game behaves normally.
- Measure frame CPU time/draw calls before and after (temporarily, using
  `GetFrameTime()`/`GetFPS()` or an external profiler) on both maps; expect
  fewer texture binds and no per-frame map grid scan.
- Commit results/measurement notes only if requested; no permanent benchmark
  code.
