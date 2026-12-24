# Confirmed bugfix sweep (GPU branch + headless test branch findings) — design

Date: 2026-12-24
Status: scope B approved by user

## Intent and why

Both follow-up branches (GPU rendering cache and headless logic tests) are merged
on `master` (`bd67ca6`). Audits of remaining findings plus the `v0.2.0` Release
build surfaced confirmed memory-safety bugs, use-after-free, silent state errors,
gameplay logic bugs, broken ESC navigation, and runtime warning noise. Fix scope B:
all confirmed code bugs plus targeted script/`.gitignore` hygiene, without mixing
in new features or behavior-tuning redesigns.

## Goals

- Fix all memory-safety/UB/ownership bugs listed below and verify with unit tests
  and an AddressSanitizer gameplay run.
- Fix confirmed gameplay/data bugs: map GID off-by-one and tile IDs, coin/power-up
  duplicate collision events, question-block coins uncollectible, physics neighbor
  size gaps and stale tags, `IdsMap` bounds, `Animation` initial frame skip, and ESC
  returning to menu.
- Eliminate avoidable runtime warning noise: missing font glyphs request and
  unused missing `smb_pipe.wav` load.
- Harden `scripts/play_game.py` display handling and gitignore Python bytecode.
- Leave a green, warning-free (for the new warnings) headless test suite and an open
  PR to `master`.

## Non-goals (explicitly excluded)

- `R_BULLET_BILL` / `BLUE_BULLET_BILL` cannon variants (missing feature).
- `DeadComponent` unused tag cleanup (design/cleanup).
- `TextComponent` `uint16` saturation vs widening (design choice); rename of
  `decreseValueBy` (cosmetic).
- `GameTextComponent` 51-tick TTL or `BounceComponent` 13-frame cadence (already
  correct and pinned by tests).
- Question-block coin pop velocity retuning (leave initial `speedY` and clamp
  constants unchanged).
- Restart flow feature enablement (restarting is unreachable today; only prevent
  `~Game`/`world` leaks/double-free and `reset()`+`destroyWorld()` redundancy if
  touched locally — do not wire Enter/restart UI).
- `BUILD_TESTING` default change or pushing tags/releases/merging the PR.

## Anti-goals

- Breaking the existing 43 headless tests (updating a test is allowed only when
  the test locked in a bug or synthetic pre-condition this spec changes).
- Fixing `pMap_` leaks by adding `delete pMap_` before removing `MapRenderer`'s
  shallow `GameMap` copy — that would double-free. Ownership changes must land
  together.
- Touching user's untracked PNGs in `assets/imgs/NES - ...` in the main checkout.
- Touching `scripts/play_game.py`'s working Xvfb isolation model or its behavior
  of setting `MARIO_MAKER_LOG=1` for child sessions (intentional, documented).

## Constraints

- Branch from latest `master` (`bd67ca6`) in worktree
  `.claude/worktrees/bugfix-sweep` with branch `fix/confirmed-bug-sweep`.
- Build in `/tmp/mm-bugfix-build` (and ASan build `/tmp/mm-bugfix-asan`); use local
  tmxlite overrides when needed (`-DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include
  -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so`).
- Game target is C++17; GoogleTest target is C++17. Raylib 6.2 APIs:
  `IsImageValid`, `IsTextureValid`, `IsSoundValid`, `FileExists`, `KEY_NULL`,
  `SetExitKey`, `SetTraceLogCallback`. tmxlite `Tileset::getFirstGID()` exists.
- ECS allocator rule: `World` destroys/deallocates systems via
  `std::allocator_traits<SystemAllocator>::destroy(systemAlloc, ptr)` and
  `deallocate(systemAlloc, ptr, 1)` — `registerSystem` rollback must use that
  same allocator path (or `delete` is forbidden due to `rebind_alloc` state).
- Linking new system sources into `mario_maker_tests` (verified clean headless):
  add `src/Log.cpp`, `src/GameMap.cpp`, `src/systems/TileSystem.cpp`, and
  `src/systems/EnemySystem.cpp` to `LOGIC_SYSTEM_SOURCES` in `tests/CMakeLists.txt`.
  Never add `SoundSystem.cpp`, `AudioManager.cpp`, `Game.cpp`, `Menu.cpp`, or
  renderers to tests. `Log.cpp` does not call Raylib in its writer path.
- `/commit-policy` governs every commit (`fix`/`test`/`chore`/`docs` Conventional
  Commits header, 2–3 line body, `Assisted-by: <harness>:<model>`, no
  `Co-Authored-By`). One commit per logical fix (or tightly coupled safety pair)
  including its regression tests, each green.

## Approaches considered

- **A — Critical & high-impact only.** Skips medium physics/animation/script bugs;
  leaves confirmed bugs open. User declined.
- **B — Full confirmed-bug sweep (chosen).** Covers all confirmed code bugs and
  non-invasive script/gitignore hygiene; excludes design choices and missing
  features listed above.
- **C — B plus behavior tweaks.** Mixes tuning choices with bug fixes. Excluded.

## Design of fixes (grouped by plan task)

### 1. `GameMap` texture storage, ownership, and GID fix

- In `include/Components.h`: replace `struct TileTexture_ { Texture2D texture;
  int8_t id; }; typedef TileTexture_* TileTexture;` with a plain value struct
  `struct TileTexture_ { Texture2D texture{}; unsigned int id = 0; };` (or
  `Texture2D texture` with brace init in GameMap) and remove the pointer typedef.
- In `GameMap`:
  - `mapTextureTable_` and `getTextureTable()` use
    `std::map<unsigned int, TileTexture_>`.
  - Delete copy constructor and copy assignment (`GameMap(const GameMap&) =
    delete; GameMap& operator=(const GameMap&) = delete;`).
  - Initialize `graphicsLayer_` and `backgroundLayer_` to `nullptr` in ctor; dtor
    calls `unloadTextures()`, then `delete[]`s each non-null row and the outer
    `graphicsLayer_` / `backgroundLayer_` arrays safely.
  - `unloadTextures()` unloads only valid textures (`IsTextureValid`) and calls
    `mapTextureTable_.clear()`, so calling twice is safe and idempotent.
  - `getTexture(id)` returns `it->second.texture` and throws
    `std::runtime_error("Texture not found")` (include `<stdexcept>`).
  - `loadMapTiles` / `loadLayers` GID fix: keep raw GIDs in `graphicsLayer_` /
    `backgroundLayer_`; skip inserting `0` into `usedTilesSet`; compute
    `firstGID = tileset.at(0).getFirstGID()` and `gid = tile.ID + firstGID`; match
    `usedTiles.count(gid)`; store in `mapTextureTable_` under key `gid` (and
    `id = gid`); crop with `tile.imagePosition.x` (no `-16`), `tile.imagePosition.y`,
    `tileSize`. Check `IsImageValid` on loaded/cropped image and `IsTextureValid`
    on loaded texture — on failure clean up image and throw `std::runtime_error`
    rather than inserting an invalid `{id=0}` texture. (Multi-tileset maps remain
    unsupported as before; `loadMapTiles` uses tileset 0.)

### 2. `MapRenderer` non-owning map pointer, bake exception guard, `Game::~Game`

- `MapRenderer` holds `GameMap* map_;` (non-owning, initialized `map_(map)`), all
  `map_.` member accesses become `map_->` (including template `bakeChunks` in
  `MapRenderer.h`). `~MapRenderer` unloads only its own chunks, never
  `map_->unloadTextures()` (owned by `GameMap`).
- `bakeChunks` wraps the draw loop in `try { ... } catch (...) { EndTextureMode();
  throw; }` so `EndTextureMode()` always runs after `BeginTextureMode()`. Remove
  pointless `(void) world;` in `MapRenderer::render` where `world` is used.
- `Game::~Game` order:
  1. `if (world_) { world_->destroyWorld(); world_ = nullptr; }` (never `delete
     world_`).
  2. `delete mapRenderer;` (before `pMap_`), `delete textureRenderer;`, `delete
     enemiesRenderer;`, `delete objectRenderer;`, `delete textRenderer_;`.
  3. `delete pMap_;` (now safe: sole `GameMap` owner, non-copyable).
  Null-init pointers in `Game` ctor init/body or set to `nullptr` after delete for
  safety.
- Avoid second `WindowShouldClose()` call when logging loop exit reason if trivial.

### 3. `EnemySystem` kill-path use-after-free

- In `killEnemyWithFireball` and `killEnemyWithJump`:
  - Before any `removeAll()`, save plain values: `const Enemy::Type type`,
    `const bool wasBig`, `const Rectangle collisionBox` (for jump already
    `collisionRec`), and pre-kill kinetic speeds
    `float prevSpeedX = kinetic ? kinetic->speedX_ : 0.0f, prevSpeedY = ...`.
  - After any `removeAll()`, never read `enemyComponent`, `aabb`, or `kinetic`
    handles — use the saved values. In fireball KOOPA case adjust local
    `collisionBox.width/height` and assign fresh `AABBComponent` after switch
    (already assigned at line ~105 — set local `collisionBox` once and assign
    fresh `AABBComponent(collisionBox)` uniformly instead of re-reading `aabb`).
  - After fireball switch, `if (!textureComponent) return;` before using it
    (covers `default` case).

### 4. ECS `unsubscribeAll` multiple-inheritance fix

- Replace `void unsubscribeAll(void* subscriber)` with:
  ```cpp
  template<typename T>
  void unsubscribeAll(T* subscriber)
  ```
  using an iterator over `subscribers` and `std::remove_if` predicate
  `[subscriber](Internal::BaseEventSubscriber* s) { return dynamic_cast<T*>(s) ==
  subscriber; }`, erasing empty map entries via `it = subscribers.erase(it)`.
  `BaseEventSubscriber` has a virtual destructor (`ECS.h:156`), so `dynamic_cast`
  from each base subobject back to complete object `T` computes the exact
  complete-object pointer offset regardless of inheritance layout.
- All callers pass `this` (typed pointer); tests passing `&s` deduce `T` cleanly.

### 5. ECS lifecycle safety and Flag/Camera pointer init

- `World::registerSystem`: `systems.push_back(system)` then `try {
  system->configure(this); } catch (...) { systems.pop_back(); try {
  system->unconfigure(this); } catch (...) {} std::allocator_traits<
  SystemAllocator>::destroy(systemAlloc, system); std::allocator_traits<
  SystemAllocator>::deallocate(systemAlloc, system, 1); throw; } return system;`.
- `World::~World`: unconfigure and destroy/deallocate **both** `systems` and
  `disabledSystems` (they are disjoint because `disableSystem`/`enableSystem`
  move entries between them) before destroying entities. Guard `unconfigure` in
  try/catch so one misbehaving `unconfigure` cannot abort world teardown.
- `World::tick`: iterate a snapshot copy (`auto snapshot = systems;`) and for each
  `system` in `snapshot`, tick only if still present in `systems`
  (`std::find(systems.begin(), systems.end(), system) != systems.end()`).
  Prevents `systems` reallocation/erase invalidation when `FlagSystem`
  enables/disables itself during `PhysicSystem::tick` or its own `tick`.
- `FlagSystem` ctor init: `winner_(nullptr), state_(NONE), winningFlag_(nullptr),
  flagPoleBottom_(0.0f), finalPole_(nullptr)`; in `tick` guard all three pointers
  (`if (winner_ && winningFlag_ && finalPole_)`) and guard `winner_->get<
  AABBComponent>()` etc. not needed for valid flow.
- `CameraSystem` ctor init `pCamera_(nullptr)`; in `followLeadPlayer` guard
  `if (!pCamera_) return;`.

### 6. Score guards and duplicate collision/collectible dispatch

- `ScoreSystem` ctor init `textCoinCounter_(nullptr), textScoreCounter_(nullptr)`.
  - `receive(CollisionWithCoinEvent)`: early return if `!textCoinCounter_ ||
    !textScoreCounter_ || !event.coin || event.coin->isPendingDestroy()`; get
    `auto obj = event.coin->get<ObjectComponent>(); if (!obj) return;` and
    switch on `obj->type` instead of re-fetching handle. Keep `world->destroy` at
    end. Pending-destroy early-return makes coin pickup idempotent.
  - `receive(AddScoreEvent)`: early return if `!textScoreCounter_`.
- `PhysicSystem`:
  - In `checkCollisionWithObject` and `checkCollisionWithCollectible`, early
    return / do nothing when either involved entity is null or
    `isPendingDestroy()` (`checkCollisionWithObject` returns `false` or `true`
    matching existing semantics — for pending coin return `true` or handle via
    caller skip so no physics push on dead coin).
  - In player-vs-object loop (`each<ObjectComponent, AABBComponent,
    SolidComponent, TextureComponent>`) skip when player `isPendingDestroy() ||
    obj->isPendingDestroy()`, and between `checkXCollision` and
    `checkYCollision` add `if (obj->isPendingDestroy()) continue;`.
  - In outer kinetic collision loops skip `ent->isPendingDestroy()` movers and
    `object->isPendingDestroy()` candidates.
- Result: a partial-overlap coin pickup emits once (+1 coin, +100 score, one sound
  event); manual duplicate events for a pending-destroy coin also count once.

### 7. Question-block coin collectible

- In `TileSystem::createCoin` add `coin->assign<SolidComponent>();`. Without
  `TileComponent` it will not enter static `IdsMap` tile lookups, and it now
  matches the player-object loop (`ObjectComponent, AABBComponent,
  SolidComponent, TextureComponent`) and kinetic-solid loops as intended.
- Leave coin `KineticComponent(0.0f, -80.f)` speed and `MAX_SPEED` clamps unchanged.

### 8. Physics tags, neighbor lookup generalization, and guards

- At start of `PhysicSystem::tick` (after `checkIfOutsideWorld`, before
  `applyGravity` and collision checks): remove `TopCollisionComponent`,
  `BottomCollisionComponent`, `LeftCollisionComponent`, `RightCollisionComponent`
  on entities with `KineticComponent, AABBComponent` that do **not** have
  `PlayerComponent` or `EnemyComponent`? **Decision:** clear on all
  `KineticComponent, AABBComponent` entities except `PlayerComponent` and
  `EnemyComponent` (whose systems run before Physic and already consume/clear
  their own tags) and `TileComponent`? `TileComponent` tiles also run `TileSystem`
  after Physic — clearing tile tags at start of Physic happens *before* this tick's
  collisions, so safe; but to keep change minimal and avoid touching any
  pre-existing test behavior for Player/Enemy, clear leftover directional tags on
  `KineticComponent, AABBComponent` entities lacking `PlayerComponent` and lacking
  `EnemyComponent` **before** this tick's collision checks. Update the two plain
  `Walk` synthetic cases in `tests/test_physic.cpp` (`WalkSpeedAndCollisionTagsDrive
  VelocityAndFlip` lines ~147–170 without `PlayerComponent`) to drive real wall
  collision via Physic or assert via a real collision scenario, plus add a
  wall-removed stale-tag regression test for a Walk body with no other tag-clearing
  system.
- Replace both hardcoded `getNeighborIds` overloads (`IdsMapComponent` and
  `SpacialHashMapComponent`) with one generic expanded-cell-box algorithm:
  - `int x0 = floor(left() / GAME_TILE_SIZE)`, `y0 = floor(top() / GAME_TILE_SIZE)`;
    `int x1 = max(x0, floor((right() - 1.0f) / GAME_TILE_SIZE))`,
    `y1 = max(y0, floor((bottom() - 1.0f) / GAME_TILE_SIZE))` (occupied cell
    rectangle `x0..x1`, `y0..y1`).
  - Loop `j` from `y0 - 1` to `y1 + 1`, `i` from `x0 - 1` to `x1 + 1`; skip cells
    inside `[x0..x1] x [y0..y1]` (the body's own footprint); for `IdsMap` insert
    `map->get(i, j)` into `std::unordered_set<int>` neighbors; for spatial hash
    push `map->get(i, j)` bucket set into `std::vector<std::unordered_set<int>>`
    `neighbors`.
  - For existing 1x1, 1x2, 2x2 grid-aligned bodies this produces the exact same
    neighbor cells as the old hardcoded lists, and also handles 2x1 (64x32 flat),
    3xN, and odd sizes.
- Remove dead `else { kinetic = new KineticComponent(); ... }` allocation in
  `checkYCollision`/`checkXCollision` (`if (!kinetic) return;` early branch so no
  code dereferences the stack-local fallback or leaks heap).
- `checkIfBreakComponent`: guard missing static map handle (early return if
  absent, though unreachable via tick) and change `checkKineticStaticCollisions`
  static-map throw message to `"There isn't any staticMapEntity!"`.
- `BounceComponent::getHeight()`: add `if (frames <= 0) return 0;` before
  decrement so a 14th direct call never indexes `height[-1]` (normal 13-call
  sequence unchanged).
- `IdsMapComponent::set`: check `x >= 0 && y >= 0 && x < (int)width_ && y <
  (int)height_` with signed `int` casts. `IdsMapSystem` multi-tile loop uses
  `floor` for start cells and `ceil` (exclusive end, i.e. iterate while `i*32 <
  right` / `j*32 < bottom`) so partially occupied edge rows/columns are included.

### 9. Animation initial frame timing

- `AnimationComponent` ctor initializes `counter{0}` (keep `currentTexture=0`).
- In `PlayerSystem::setAnimation`, after the switch when an `AnimationComponent`
  exists and its `textures` vector is non-empty, set
  `playerEntity->get<TextureComponent>()->textureId_ = anim->textures.front()`
  (before existing width/height adjustments) so frame 0 is actually displayed
  while `counter` counts from 0. Keep `duration + 1` cadence (`>` comparison
  unchanged).

### 10. ESC returns to menu / quits from menu cleanly

- After `InitWindow` in `Menu` ctor call `SetExitKey(KEY_NULL)` so pressing ESC
  does not set GLFW's persistent `WindowShouldClose` flag.
- In `Menu::menuLoop` break out of the menu loop (to existing font unload,
  `CloseAudioDevice`, `CloseWindow`) when `IsKeyPressed(KEY_ESCAPE)` (checked
  after returning from `startGame()` so pressing ESC inside game is consumed by
  game loop and does not also exit menu — use `IsKeyPressed` edge detection and
  consume at start of frame before menu handling or ignore one frame on return
  from `startGame()` via a bool flag `skipEscapeThisFrame`).
- In `Game::mainLoop` set `run = false` when `IsKeyPressed(KEY_ESCAPE)` (not
  `IsKeyDown`) so ESC exits game loop to menu without quitting process.

### 11. Font and sound load warnings

- Add a local helper in `TextRenderer.cpp` and `Menu.cpp` building the 90
  codepoints present in `SuperMario256.ttf`: ASCII `32..126` excluding
  `{38, 96, 123, 125, 126}`; pass `codepoints.data(), (int)codepoints.size()` to
  `LoadFontEx` at all three sites (`TextRenderer` size 16, `Menu` title size 40 and
  text size 32). No missing-glyph warning; all characters rendered by HUD/menu
  (`0-9`, letters, `x`, spaces, punctuation used) remain present.
- In `AudioManager` load sounds via a small helper that checks `FileExists(path)`
  before `LoadSound` and `IsSoundValid(sound)` before inserting into `soundMap_`;
  missing/invalid files log a single `Log::warn` (not Raylib's `FILEIO` failure)
  and are omitted from `soundMap_` (`playSound` already ignores missing IDs and
  `UnloadSound` loops only inserted valid entries). Remove or let the helper skip
  `smb_pipe.wav` — either way no `LoadSound` call on missing path.

### 12. `play_game.py` hardening, `.gitignore`, and docs

- `.gitignore`: add `__pycache__/` and `*.py[cod]`. Delete generated untracked
  `scripts/__pycache__/` directory only (leave user's PNG files untouched).
- `scripts/play_game.py`:
  - Normalize empty/whitespace `--display` (`if display is not None and not
    display.strip(): display = None`) in `ensure_xvfb`.
  - Harden `:0` guard via a small pure helper (e.g. `is_live_local_zero_display(d)`)
    that refuses local display number 0 including `:0`, `:0.1`, `:00`,
    `localhost:0`, `unix:0` (host empty or `localhost` or `unix`).
  - Explicit `--display` failure messages include `pick` and `log_path`; terminal
    auto-pick failure message includes last exit status / log path if any rather
    than only blaming display contention. Avoid holding the global pick lock
    during explicit-display startup if simple.
  - Add pure-helper unit tests in `scripts/test_play_game.py` (`unittest`)
    runnable with `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest -v
    scripts.test_play_game` (or run from `scripts/`) without starting Xvfb.
- Update `AGENTS.md`: remove fixed rough edges (question-block coins,
  `DeadComponent` note keep if still unfixed, `Game` dtor leaks, missing
  `smb_pipe.wav` warning noise note -> now skipped cleanly), document ESC returns
  to menu (`ESC` in menu quits), mention added test sources. Update
  `docs/compilation.md` with post-sweep clean build result.

## Verification

- Headless `ctest` (`env -u DISPLAY -u WAYLAND_DISPLAY ctest ...`) passes all
  existing and new tests; baseline before sweep is 43/43 green.
- Clean Debug and Release builds compile with 0 project warnings (specifically
  `GameMap` `malloc` `-Wstringop-overflow` gone).
- Xvfb checks with `scripts/play_game.py` / custom sequence using it:
  - Both `map_1.tmx` and `playground_world.tmx` run, map gids 29/232/261 render
    (non-zero texture IDs in `mapTextureTable_`), and session log has **no**
    `IMAGE`, `FONT`, or `smb_pipe.wav` warnings.
  - Sequence `Return` -> game -> `Escape` -> menu (process still alive, menu
    screenshot) -> `Return` -> game again (repeated `Game` construction/destruction
    clean) -> `Escape` -> menu -> `Escape` -> app exits `0`.
  - Kill a Goomba/Koopa via play or ASan run to exercise `EnemySystem` kill paths.
- AddressSanitizer Debug build (`-fsanitize=address`, `ASAN_OPTIONS=detect_leaks=0`
  to avoid GLX/Pulse third-party leak noise) runs map load + enemy kills without
  `heap-buffer-overflow` or `use-after-free` reports.

## Execution context

- Worktree: `.claude/worktrees/bugfix-sweep` (created from `master`), branch
  `fix/confirmed-bug-sweep`. Plan stays in main checkout gitignored path and is
  read by the implementer session from there (not committed). Spec is committed
  on `master` by path before worktree creation so it is present in the worktree.
- Implementation opens a PR to `master` (not merged) and reports results back to
  `mm-orchestrator-session` via `SendMessage`.
