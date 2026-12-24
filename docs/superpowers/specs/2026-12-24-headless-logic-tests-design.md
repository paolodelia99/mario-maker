# Headless logic and engine unit tests — design

Date: 2026-12-24
Status: approved scope; planning

## Intent and why

The repository has no automated tests, so logic changes and rendering refactors
can only be verified by running the game. Add a fast, headless GoogleTest suite
for core ECS behavior, components, and non-graphics logic systems so changes
can be verified with `ctest` without opening a window, creating a GPU context,
or initializing audio.

Real bugs uncovered by intended-behavior tests are fixed in their own commits,
separate from test commits, as agreed with the user.

## Goals

- A GoogleTest executable (`mario_maker_tests`) runnable via `ctest` that
  passes with no `DISPLAY`/`WAYLAND_DISPLAY` set and never calls `InitWindow`,
  `InitAudioDevice`, `LoadTexture`, or other GPU/audio APIs.
- Cover:
  - ECS world, entity, component, event, and system lifecycle (`ECS.h`).
  - Core component helpers (`AABBComponent`, `WalkComponent`,
    `FireBulletComponent`, `TextComponent`, `GameTextComponent`,
    `BounceComponent`, `VerticalGrowComponent`).
  - Logic systems: `TimerSystem`, `AnimationSystem`, `IdsMapSystem`,
    `ScoreSystem`, `CameraSystem`, and deterministic core parts of
    `PhysicSystem` (gravity, parachute, force/friction/clamp, walk, floor
    collision, out-of-world cleanup, map precondition checks).
- Fix the four confirmed logic/precondition bugs below in separate commits
  from tests, using red-then-green verification.
- Document how to configure, build, and run the tests in `AGENTS.md`.

## Non-goals

- No renderer tests, `Game`/`Menu` tests, map-file loading tests (`GameMap`
  loads GPU textures), `SoundSystem`/`AudioManager` tests, or flag/cutscene
  sequence tests.
- No `PlayerSystem`/`EnemySystem` behavior suites in this pass (they link
  cleanly, but AI/state logic is larger and out of the "basic engine" scope).
- No deep-physics parity harness, fuzzing, sanitizer CI, coverage dashboard,
  or benchmark suite.
- No gameplay redesign: do not change tick rates, force/friction constants,
  score values, or public signatures.

## Anti-goals

- Tests that pass only by opening a window, connecting to X11/Wayland, or
  loading sprite textures/audio files.
- Tests that bake in known bugs, undefined behavior, or incidental memory
  addresses as expected behavior.
- Mixing a production bug fix into a `test:` commit or mixing multiple
  unrelated bug fixes into one commit.
- Touching top CMake lines that the GPU-rendering PR edits unnecessarily.

## Constraints

- Work in a dedicated worktree under `.claude/worktrees/`, branched from
  `master` independently of `feat/gpu-rendering-cache` (currently checked out
  in `.claude/worktrees/gpu-rendering-cache`). Proposed path:
  `.claude/worktrees/unit-tests`, branch `test/headless-logic-tests`.
- The implementation plan lives in the main checkout under gitignored
  `docs/superpowers/plans/`; plans are not committed. Specs are versioned.
- GoogleTest 1.18 is installed system-wide (`/usr/lib/cmake/GTest`).
  `GTest::gtest_main` declares `cxx_std_17`; explicitly set C++17 on the test
  target (`CXX_STANDARD 17`, `CXX_STANDARD_REQUIRED ON`) while leaving game
  target properties alone on this branch.
- ECS is header-only in default RTTI builds (`ECS_TYPE_IMPLEMENTATION` is
  empty in `Components.h`); do not define `ECS_NO_RTTI`.
- ECS API specifics to respect in tests:
  - entities get IDs starting at 1 (`0` invalid); create via `world->create()`
    and add components via `entity->assign<T>(...)` (there is no
    `World::assign`).
  - `world->destroy(entity)` is deferred (`isPendingDestroy()` true,
    skipped by `each`, still returned by `getById` until `cleanup()` or the
    next `tick()`). Use `entity->isPendingDestroy()` and `world->getById(id)`
    after cleanup to assert deletion.
  - `createWorld()` / `destroyWorld()` manage `World` lifetime; `~World`
    deletes registered system pointers. Never delete stack systems manually
    and never use stack-allocated systems with `registerSystem`.
- `/commit-policy` governs every commit.

## Approaches considered

- **A — Dedicated test target compiling explicit logic sources (chosen).**
  `mario_maker_tests` compiles the six logic system `.cpp` files plus
  `tests/*.cpp`, links `GTest::gtest_main` and `raylib` (for `GetCollisionRec`
  math) and `${TMXLITE_LIBRARIES}`. Minimal CMake surface, no production
  refactor, clean merge with the GPU branch. Cost: explicit source list to
  maintain as new headless systems are added.
- **B — Extract a `mario_maker_core` static library.** Cleaner long-term link
  boundary, but restructures CMake for game and tests and conflicts with the
  parallel build/renderer work. Not needed for the first test pass.
- **C — Link the whole game or stub window/GPU/map loaders.** Pulls in GPU/map
  initialization, harder to keep headless, larger scope. Rejected.

## Design

### 1. CMake and test harness

- Root `CMakeLists.txt`: append only at the very end (after existing
  `target_link_libraries(mario_maker ...)`):
  ```cmake
  include(CTest)
  if(BUILD_TESTING)
      add_subdirectory(tests)
  endif()
  ```
  Do not modify lines 1–36 (the GPU branch changes those). `file(GLOB src ...)`
  only scans `src/*.cpp`, `src/systems/*.cpp`, `src/renderers/*.cpp`, so
  `tests/*.cpp` never enters `mario_maker`.
- `tests/CMakeLists.txt`:
  - `find_package(GTest REQUIRED)`, `include(GoogleTest)`.
  - `add_executable(mario_maker_tests ...)` listing explicitly:
    - test files under `tests/` (no separate `main`; `GTest::gtest_main`),
    - `${CMAKE_SOURCE_DIR}/src/systems/TimerSystem.cpp`
    - `${CMAKE_SOURCE_DIR}/src/systems/AnimationSystem.cpp`
    - `${CMAKE_SOURCE_DIR}/src/systems/IdsMapSystem.cpp`
    - `${CMAKE_SOURCE_DIR}/src/systems/ScoreSystem.cpp`
    - `${CMAKE_SOURCE_DIR}/src/systems/CameraSystem.cpp`
    - `${CMAKE_SOURCE_DIR}/src/systems/PhysicSystem.cpp`
    Never glob `src/systems/*.cpp` (would pull in `SoundSystem.cpp`).
  - `target_include_directories(mario_maker_tests PRIVATE ...)` for `include`,
    `include/systems`, `include/renderers`, and `${TMXLITE_INCLUDE_DIR}`.
  - `target_link_libraries(mario_maker_tests PRIVATE GTest::gtest_main raylib
    ${TMXLITE_LIBRARIES})` (`raylib` CMake target propagates `m`, Threads, X11,
    OpenGL, etc.; linking does not open a window).
  - `set_target_properties(mario_maker_tests PROPERTIES CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON)`.
  - `gtest_discover_tests(mario_maker_tests)` for per-test CTest discovery.
- Build/run commands (use local tmxlite overrides when not installed):
  ```bash
  cmake -S . -B /tmp/mm-build-tests -DCMAKE_BUILD_TYPE=Debug \
    -DBUILD_TESTING=ON \
    -DTMXLITE_INCLUDE_DIR=/tmp/mm-deps/include \
    -DTMXLITE_LIBRARIES=/tmp/mm-deps/lib/libtmxlite.so
  cmake --build /tmp/mm-build-tests -j"$(nproc)"
  env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir /tmp/mm-build-tests --output-on-failure
  ```
- `tests/TestWorld.h`: small RAII helper `WorldScope` owning a world created by
  `ECS::World::createWorld()` and calling `world->destroyWorld()` in its
  destructor. Each test gets a fresh `WorldScope` and keeps subscriber objects
  alive until the world is destroyed.

### 2. Coverage by suite

All assertions test intended, deterministic behavior. Floating-point checks
use `EXPECT_NEAR(actual, expected, 1e-4)`.

1. **`test_ecs.cpp` — ECS world/components/events/systems**
   - Entity creation: first ID is 1, second 2; `getById(0)` is `nullptr`;
     `getById` finds created entity; `getCount()` reflects count.
   - Component lifecycle: `assign<T>(...)` creates, second `assign` replaces
     value; `has<T>()` and `get<T>()` work; `remove<T>()` removes and returns
     true, second `remove` returns false; handles not used after remove.
   - Deferred destroy: after `world->destroy(e)`, `e->isPendingDestroy()` is
     true, `world->each<T>` skips it, `world->getById(id)` is still non-null
     before cleanup, then after `world->cleanup()` (or `world->tick(0.0f)`)
     `getById(id)` is `nullptr`. Calling `destroy` twice on a pending entity
     emits `Events::OnEntityDestroyed` only once.
   - `world->reset()`: destroys all entities and resets IDs so next entity has
     ID 1; systems remain registered and can still tick.
   - Events: custom `struct TestEvent { int value; };` and local subscriber
     type `struct RecordingSubscriber : ECS::EventSubscriber<TestEvent>`.
     `emit` delivers synchronously in subscription order; `unsubscribe`
     removes that subscriber and leaves others working; two separate
     single-event subscribers for `EventA` and `EventB` plus one shared-style
     test? To avoid multiple-inheritance pointer-offset issues, test
     `unsubscribeAll` with one `SubscriberA` subscribed to `EventA` and
     another `SubscriberB` for `EventB`, then call `world->unsubscribeAll(subA)`:
     emitting `EventA` does not call `subA` (empty-bucket erase path), emitting
     `EventB` still calls `subB`; then a second test subscribes `subA` and
     `subA2` to `EventA`, calls `unsubscribeAll(subA)`, verifies `subA2` still
     receives `EventA` (non-empty vector case) and `unsubscribeAll` removes
     nothing belonging to `subA2`. (For cross-event same-object check, use a
     single class deriving only one `EventSubscriber` base per instance.)
   - Systems: a small custom `RecordingSystem : ECS::EntitySystem` subclass
     registered with `new` in known order ticks in registration order;
     `disableSystem` skips it, `enableSystem` runs it again (note enabling
     appends it to end of system list — assert membership/set or single
     re-enabled system, not original position).
2. **`test_components.cpp` — component helpers**
   - `AABBComponent({10, 20, 40, 60})`: `left=10`, `right=50`, `top=20`,
     `bottom=80`, `getCenterX=30`, `getCenterY=50`; `setLeft(12)` -> `x=12`;
     `setRight(50)` -> `left=10`; `setTop(5)` -> `top=5`; `setBottom(50)` ->
     `top=-10`; `setCenterX(30)` -> `left=10`; `operator+(Vector2{2,-3})`
     offsets x/y without mutating original; `setWidth(-5)`/`setHeight(-5)`
     ignored, `0` accepted.
   - `WalkComponent()` default `speed=-0.6f`, `invertSpeed()` flips sign;
     `WalkComponent(0.8f)` stores `0.8f`.
   - `FireBulletComponent(10)` and `setUpperBound` (`0` accepted, `-1` ignored).
   - `TextComponent` (`COIN_COUNTER`, `{0,0}`, `0`): `incrementValueBy(5)` ->
     `5`; `incrementValueBy(0)` unchanged; `decreseValueBy(2)` -> `3`;
     `decreseValueBy(0)` unchanged. Do not assert uint16 wrap.
   - `GameTextComponent` (`timeToLive` 50 default): `setTimeToLive(2)` ->
     `destroy()` false, false, true (calls 1,2,3). Also default TTL false for
     50 calls and true on 51st.
   - `BounceComponent`: 13 calls to `getHeight()` produce exactly
     `{-1,-4,-1,-1,0,0,1,1,1,2,3,1,-2}`, `finished()` becomes true at call 13;
     never call a 14th before `reset()`; `reset()` restores `finished()==false`
     and next `getHeight()` `-1`.
   - `VerticalGrowComponent(2, true)`: `isGoingUp()` true; two `finished()`
     calls — first false, second true; `wait()` once keeps `isGoingUp()` true,
     second `wait()` flips it false and resets frames so the next two
     `finished()` calls are false then true.
3. **`test_timer_animation.cpp` — TimerSystem and AnimationSystem**
   - `TimerSystem` (`time=2`): tick 1 -> `time==1`, no callback, component
     present; tick 2 -> `time==0`, callback called exactly once, component
     still present; tick 3 -> `TimerComponent` removed, callback count still
     1. Initial `time=0` (and `-1`) removed on first tick without callback.
   - `AnimationSystem`: non-empty vector only. To test cadence independent of
     the constructor's initial `counter=duration`, explicitly set `counter=0`
     after creating `AnimationComponent` (initial skip is a separate
     non-goal): `duration=2`, textures `{A, B, C}`:
     - loop=true: ticks 1–2 counter 1/2 and texture stays `A`; tick 3 advances
       to `B` with counter reset to 0; ticks 6 advances to `C` and tick 9
       wraps back to `A` (`(2+1)%3 == 0`).
     - `flipH=true`/`flipV=true` toggles flags only on advance ticks.
     - `loop=false` with 3 frames from `currentTexture=0`: transition to index
       1 (`B`), then to index 2 (`C`); when `C` assigned, `AnimationComponent`
       is removed and `TextureComponent` retains `C` on further ticks.
     - Entity with `AnimationComponent` but without `TextureComponent` is
       ignored by the system (do not rely on it to advance).
4. **`test_spatial_map.cpp` — IdsMap/SpacialHashMap and IdsMapSystem**
   - `IdsMapComponent(4,3)` initialized to `-1`; `set`/`get`; out-of-bounds
     (`-1`, `width`, `height`) get returns `-1`; negative/out-of-bounds `set`
     ignored; `clear()` resets to `-1`.
   - `SpacialHashMapComponent(4,3)`: `set(x,y,id)` stores multiple IDs per
     cell (set semantics, no duplicates), erases `-1` sentinel for populated
     cell; out-of-bounds `get` returns `{-1}`; **`set(x,y,-1)` on an already
     populated cell overwrites it to `{-1}`** (fails before fix);
     **`clear()` empties all populated cells back to `{-1}`** (fails before
     fix).
   - `IdsMapSystem`: with a kinetic map entity
     (`SpacialHashMapComponent` + `KineticEntitiesMapComponent`), populates
     cells for `AABB+Kinetic+Solid` entities, skips `FrozenComponent`
     entities, ignores entities missing `Solid` or `Kinetic`, and rebuilds
     without stale IDs across movement between ticks (fails before clear fix
     on moved entities — write test asserting old cell no longer contains the
     mover after move; since sets are cell buckets, assert old cell does not
     contain its ID after second tick). Without a kinetic map entity, `tick`
     throws `std::invalid_argument`. Use grid-aligned 32x32 boxes so current
     1-cell branch is unambiguous.
5. **`test_score.cpp` — ScoreSystem**
   - Setup order: create `COIN_COUNTER` and `SCORE_COUNTER` `TextComponent`
     entities **before** `world->registerSystem(new ScoreSystem())`. Also
     create a dummy `PlayerComponent` entity for events (ScoreSystem only
     reads `event.coin`).
   - Coin events via `world->emit<CollisionWithCoinEvent>` on a coin entity
     with `ObjectComponent` and `AABBComponent`:
     - `Object::COIN`: coin +1, score +100;
     - `Object::COIN_10`: coin +10, score +100;
     - `Object::COIN_30`: coin +30, score +100;
     - `Object::COIN_50`: coin +50, score +100.
     After each emit, `coin->isPendingDestroy()` is true; after
     `world->cleanup()`, `world->getById(id)` is `nullptr`.
   - `AddScoreEvent(200, {10,20})` increments score by 200 and creates a
     `GameTextComponent` with text `"200"` and TTL 50; `AddScoreEvent(50,
     {10,20}, true)` adds 50 and creates `"1 UP"`. Default TTL GameText
     entities are queued for destroy by `tick` after 51 ticks and removed
     after cleanup.
6. **`test_camera.cpp` — CameraSystem**
   - `CameraComponent({352,208},{352,208},0,1)` camera entity exists before
     `registerSystem(new CameraSystem(704, 416, 2000, 1000))`.
   - **Bug-fix precondition:** with an empty world (no `CameraComponent`),
     `registerSystem(new CameraSystem(...))` throws `std::invalid_argument`
     rather than dereferencing null (and leaked system pointer cleaned by
     deleting on throw — see plan). Fix checks entity before `->get`.
   - Follow and clamp: player `PlayerComponent+AABBComponent({500,100,32,32})+
     LeadCameraComponent`, initial target `(352,208)` -> after one tick
     `target.x==532`, `target.y==100`. Boundary clamps: player far left of
     map keeps `target.x >= 352`; beyond right map bound clamps to
     `2000-352=1648`; `target.y` clamps within `[208, 1000-208]`.
   - Defreeze/freeze via `tick` (no direct private calls): player top-left at
     `{400,200}`:
     - frozen enemy at `{400+528, 200}` (exact inclusive threshold `3*704/4
       = 528`) loses `FrozenComponent`;
     - frozen enemy at `{400+529, 200}` keeps `FrozenComponent`;
     - cannon entity (`CannonComponent+AABBComponent`) far at `{400+600,200}`
       gets `FrozenComponent` (cannon loop visits all cannons, unlike enemy
       loop which only visits currently-frozen enemies); close cannon loses
       `FrozenComponent`.
7. **`test_physic.cpp` — PhysicSystem basic deterministic behavior**
   - Helper in `test_physic.cpp` `setupMaps(world, widthTiles, heightTiles)`
     creates one entity with `IdsMapComponent` + `StaticEntitiesMapComponent`
     and one with `SpacialHashMapComponent` + `KineticEntitiesMapComponent`
     (each initialized to size `widthTiles` x `heightTiles`). `PhysicSystem`
     requires both before any `tick` (kinetic spatial hash cells left
     unpopulated `{-1}` where testing static-only collisions).
   - **Bug-fix precondition:** with a world missing `IdsMapComponent` +
     `StaticEntitiesMapComponent` (even if kinetic map entity exists),
     `world->tick(0.0f)` throws `std::invalid_argument` instead of null
     dereference in `checkIfOutsideWorld` (`PhysicSystem.cpp:418`).
   - Gravity + parachute + forces scenarios (non-`Solid` AABB bodies so
     collision loops skip them; assert with `EXPECT_NEAR(..., 1e-4)`):
     - Free fall: body at `(32,32,32,32)`, `Kinetic(0,0)`, `Gravity`:
       tick 1 -> `y == 32`, `accY == GRAVITY`, `speedY == GRAVITY*FRICTION`;
       tick 2 -> `y == 32 + GRAVITY*FRICTION`, `accY == 2*GRAVITY`,
       `speedY == (GRAVITY*FRICTION + 2*GRAVITY)*FRICTION` (compare with
       `EXPECT_NEAR(..., 1e-4)` computed via expressions of `GRAVITY` and
       `FRICTION` from `Constants.h`, not rounded literals).
     - Parachute: body `Kinetic(0,0.3f)` + `Gravity`, second entity
       `ParachuteComponent(body)` -> tick 1: `y = 32 + 0.3f`,
       `accY = 0.15f/2.75f`, `speedY = (0.3f + 0.15f/2.75f) * FRICTION`.
     - Force/clamp/threshold: `Kinetic(2.5f, -3.0f)` moves by `(2.5f, -3.0f)`
       before speed update and ends with `speedX = 2.3f`, `speedY = -2.75f`;
       `Kinetic(0.07f, 0.08f)` moves by `(0.07f, 0.08f)` and ends with
       `speedX = 0` (below `0.08` threshold), `speedY = 0.08f * FRICTION`.
     - Frozen body with `Kinetic(1,1)`: position unchanged by `applyForces`.
   - `moveWalkComponents` (body without `Solid`): `Walk(-0.6f)` +
     `LeftCollisionComponent` -> walk speed becomes `+0.6f`, entity moves by
     `0.6f` in x that tick; with `RightCollisionComponent` -> `-0.6f`; with
     `EnemyComponent` and `TextureComponent` flipH updated accordingly
     (`LeftCollision` -> `flipH=true`, `RightCollision` -> `flipH=false`).
   - Static floor landing: map 20x20; static tile entity
     `AABB{64,96,32,32}+Solid+Tile`, `idsMap->set(floorId, 2, 3)`; mover
     `AABB{64,64,32,32}+Kinetic(0,0.5f)+Solid` -> after tick:
     `bottom()==96.0f`, `left()==64.0f`, `has<BottomCollisionComponent>()`,
     `has<BottomCollisionComponent>` persists and body remains stable over
     subsequent ticks (do not assert cleared tags because Physic doesn't clear
     them — consumers do).
   - Out of world: body at `left() > mapWidthTiles*32` (e.g. x = 1000 on
     20-tile map) with `AABB` is marked pending destroy after tick and gone
     after cleanup.

### 3. Bug fixes (separate commits, test-first)

Each fix follows the same sequence inside its owning task:
1. Write the specific regression tests (leave test files unstaged).
2. Build and run the filtered tests; confirm they FAIL (or for the null-deref
   fixes, observe crash/failure — run the single test via the test binary to
   isolate segfault from ctest noise).
3. Apply only the production fix below; rebuild and run the full test suite;
   confirm PASS.
4. Commit only production file(s) with a `fix(...)` `/commit-policy` message.
5. Commit the test file(s) in their own `test(...)` commit (right after, so
   tests run green at every committed commit).

The four bug fixes:

1. **`SpacialHashMapComponent::set` and `clear()` (`include/Components.h`)**
   - `set(x,y,entId)` with `entId == -1` must assign `{-1}` to the existing or
     new cell key (not insert-only), so resetting a cell works.
   - `clear()` must assign `{-1}` to every `0..width_*height_-1` bucket (or
     rebuild the map cleanly to `width_*height_` buckets of `{-1}`), not rely
     on `insert` which ignores existing keys.
2. **`ECS::World::unsubscribeAll(void*)` (`include/ECS.h`)**
   - Iterate `subscribers` with an iterator (not `auto kv` copy):
     `it->second.erase(std::remove(...), end)` mutates the real vector;
     erase empty map entries via `it = subscribers.erase(it)`, else `++it`.
3. **`CameraSystem::configure` null deref (`src/systems/CameraSystem.cpp`)**
   - Check `ECS::Entity* cameraEntity = world->findFirst<CameraComponent>();`
     and throw `std::invalid_argument("Camera Component not found in Camera
     System")` when null before getting `CameraComponent`.
   - Also consider throwing behavior of `World::registerSystem`: `registerSystem`
     pushes `system` into `systems` before calling `configure(world)`. If
     `configure` throws during `registerSystem`, `systems` already owns
     `system` (world's destructor will delete it), so tests must NOT `delete`
     the thrown pointer themselves or stack-allocate. Test just
     `EXPECT_THROW(world->registerSystem(new CameraSystem(...)), std::invalid_argument)`.
4. **`PhysicSystem` missing static map null deref (`src/systems/PhysicSystem.cpp`)**
   - In `checkIfOutsideWorld` (or at top of `tick`), find `IdsMapComponent,
     StaticEntitiesMapComponent` first; if null throw
     `std::invalid_argument("There isn't any staticMapEntity!")` before
     dereferencing. Tests assert exception type `std::invalid_argument`.
   - Also verify `checkKineticStaticCollisions` and kinetic-map messages use
     accurate types only if trivial; do not touch collision logic.

### 4. Known behaviors deliberately not locked or fixed here

- `AnimationComponent` ctor initializes `counter=duration` (immediate first
  advance): cadence tests reset `counter=0` explicitly; no constructor change.
- `TextComponent` `u_int16_t` wrap/underflow; `decreseValueBy` typo (call by
  existing name).
- `BounceComponent` 14th `getHeight()` without reset; empty `textures` vector.
- `IdsMapSystem` partial multi-tile bounds (`floor`/truncation on 48 px boxes)
  and negative-position conversion (effectively skipped); test aligned 32x32
  boxes only.
- `PhysicSystem` `new KineticComponent` memory leak fallbacks, collision tag
  persistence across ticks, and player-coin double emission from X and Y
  checks (ScoreSystem tests emit events directly; don't lock in double score).
- `ScoreSystem` assumes both `TextComponent` entities exist at `configure`
  (tests always create them first).
- `unsubscribeAll` with multiple-inheritance `void*` pointer offsets (noted
  limitation; tests use one `EventSubscriber<T>` base per subscriber).
- `SpacialHashMapComponent::set(x,y,-1)` semantics fixed to reset cell to
  `{-1}` matching existing new-cell representation.

## Verification

- Configure and build with `BUILD_TESTING=ON` at C++14 game default (and confirm
  game `mario_maker` still builds alongside tests).
- Run `env -u DISPLAY -u WAYLAND_DISPLAY ctest --test-dir ... --output-on-failure`
  from outside the repo build directory (e.g. `/tmp`) to prove headless and
  cwd-independent operation. Also run the test binary from an empty cwd.
- Verify no `src/` file changes remain outside the four bug-fix commits plus
  CMake test wiring and `AGENTS.md` docs, and every commit passes
  `/commit-policy` checks.

## Worktree and merge coordination

- Create worktree `.claude/worktrees/unit-tests` with branch
  `test/headless-logic-tests` from `master` via the worktree skill; ensure
  `.claude/worktrees/` is ignored via `.git/info/exclude` (already standard).
- Copy/read the ignored plan from the main checkout path (do not commit it).
- Build in `/tmp/mm-build-tests` so it never collides with the main checkout's
  untracked `build/` or the GPU worktree's build directories.
- Both test branch and GPU branch append/modify `CMakeLists.txt`; GPU branch
  edits lines 1, 4–5, 11, 21 while tests only append at EOF plus new
  `tests/` files, so merge is clean or trivial. `AGENTS.md` doc updates may
  require a small manual merge if GPU docs update lands first.
