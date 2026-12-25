# World 1 Levels (1-1, 1-2, 1-3) and Portals System — Design

Date: 2026-12-24
Status: implemented and verified (maps, camera regions, portals, and tests landed)

## 1. Intent and scope

Build three playable Super Mario Bros. levels — World 1-1, 1-2, and 1-3 — from the three reference PNGs in `assets/imgs/`, and add a data-driven portals system supporting both:

- **Intra-map portals**: pipe warps within one `.tmx` map — bonus rooms, bonus-room return paths, pipe-A entry from a level-intro strip to an underground main area, and exit pipes returning to the overworld flagpole section, plus a secret shortcut to the warp zone.
- **Inter-map portals**:
  - flagpole → castle-door completion transitions from 1-1 to 1-2, from 1-2 to 1-3, and after 1-3 back to the `Menu`;
  - explicit cross-map pipe warps, including the 1-2 Warp Zone pipes that skip the rest of 1-2 and jump to 1-3.

This document is the spec consumed by `docs/superpowers/plans/2026-12-24-world-1-levels-and-portals.md`.

## 2. Verified reference image analysis

The three PNGs are composite stage-viewer exports (16 px native pixel grid), not Tiled maps and not clean background plates:

| Reference | Pixel size | Native tiles (16 px) | In-game size at 32 px/tile | Regions |
|---|---|---|---|---|
| `World 1-1.png` | 3376x480 | 211 x 30 | 211 x 30 game tiles (6752x960 px) | Overworld `x=0..210, y=0..14`; enclosed bonus room `x=48..63, y=15..29`; `#1b5999` separator elsewhere in rows 15..29 |
| `World 1-2.png` | 3072x720 | 192 x 45 | 192 x 45 game tiles (6144x1440 px) | Overworld intro strip `x=0..15, y=0..14`; overworld flagpole exit strip `x=157..191, y=0..14`; underground main `y=17..29` (floor rows 28..29); bonus B room `x=96..111, y=30..44` (floor rows 43..44); Warp Zone at right `x=178..189` |
| `World 1-3.png` | 2624x240 | 164 x 15 | 164 x 15 game tiles (5248x480 px) | Single overworld band `y=0..14`; ground only at `x=0..15` (start island) and `x=129..163` (flagpole/castle island); mushroom canopies/stems and moving lifts between |

Important facts verified by pixel analysis:

- Reference ground top is row **13** (`y_game = 13*32 = 416` game px) on brown-ground levels; underground/bonus floor tops are row **28** in 1-2 main (`y_game = 896`) and 1-1 bonus, and row **43** in 1-2 bonus B (`y_game = 1376`).
- **Flagpoles**: column `x=198` in 1-1, `x=179` in 1-2's outdoor exit strip, `x=152` in 1-3; pole ball at row 2, base on row 12, ground rows 13..14. In `GameMap` the `FINAL_FLAG_POLE` object AABB bottom is its input AABB bottom; emitting TMX object `y = 12*16`, `h = 16` gives game bottom = `13*32 = 416` = ground top. `FINAL_FLAG_POLE` objects carry `<property name="left" type="bool" value="false"/>` (`left=false` -> `PoleDir::RIGHT` -> walk right toward castle; `FlagSystem` is null-safe if `PoleComponent` is absent, but the explicit property keeps the direction data-driven).
- **Castles**: standard castle sprite footprint is `80x80` native px = `5x5` game tiles (`160x160` game px), occupying rows 8..12 on ground row 13:
  - 1-1 end castle: columns `202..206` (door center `x_game ≈ 6544`).
  - 1-2 intro start castle: columns `0..4` (decor only). 1-2 end castle: columns `183..187`.
  - 1-3 start castle: columns `0..4` (decor only). 1-3 end castle is a larger variant in the sheet (base cols `155..163`); we use the clean standard `80x80` castle sprite centered on the original door center (`col = 157`, game left `157*32 = 5024`, center `5104`).
- **Marker glyphs decoded**: pixel-reading white-on-sky and white-on-black glyphs produced exact letter+arrow locations. Letters/arrows, `"WELCOME TO WARP ZONE!"` text, `4 3 2` digits, lift movement arrows, and the dashed hidden-block square at `(64,8)` in 1-1 are **viewer annotations**, not terrain.
- **120 unique 16x16 tile patterns** exist across the three PNGs. A 21-category classifier keyed by exact tile byte patterns learned from human-readable sample coordinates classifies all 120 with 0 conflicts and 0 unclassified cells.
- **Enemy sprites are absent** from all three sheets (no Goombas/Koopas drawn in the PNGs). Enemy placement must therefore be curated/algorithmic rather than extracted from pixels.

## 3. Documented assumptions (non-blocking decisions)

1. **Enemy types and placement**: use only verified working types in this codebase: `GOOMBA`, `KOOPA_TROOPA`, and pipe `PIRANHA_PLANT` (via `has_piranha_plant`). Do not use `RED_KOOPA_TROOPA` (incomplete: no `WalkComponent`/`TextureComponent` in `setEnemyType`), `BLACK_CANNON`, or Thwomps. Enemies are placed on verified flat surfaces and away from portal landing boxes; bonus rooms and the warp zone have no walking enemies.
2. **Underground bricks**: brown bricks (`brick_brown`) become breakable `bricks` entities; cyan brick tiles (`cyan_brick`) become solid unbreakable `square_brick` colliders rendered with cyan brick GID `60` so the underground keeps its cyan palette and ceilings stay solid.
3. **Hidden block and overlay text**: the dashed square at `(64,8)` in 1-1 becomes a normal visible `question_block` with `one_up_mushroom=true` (no invisible-block mechanic added). Warp-zone text/digits and letter/arrow markers are stripped to clean background (sky blue in overworld sky, black underground/void).
4. **Warp pipe destinations**: Worlds 2, 3, and 4 do not exist. In 1-2's Warp Zone, pipes labeled `4`, `3`, and `2` all target `world_1_3.tmx` (`target_portal=""`, i.e. destination map default spawn). This delivers a real level-skipping secret warp (`2` skips the remainder of 1-2 to 1-3) and keeps remapping to future worlds a pure TMX `target_map` edit. The unmarked middle underground pipe `(109,24)` in 1-2 acts as an intra-map shortcut to the Warp Zone landing (`warp_zone_land`) so the Warp Zone is reachable without NES ceiling-clipping exploits.
5. **Pipe entry input**: `"down"` vertical pipe entries require `Command::DUCK` (Down arrow on P1) while grounded; `"right"` horizontal pipe entries require `Command::MOVE_RIGHT` while overlapping the mouth trigger. All reference horizontal pipe entrances are left-facing mouths entered moving right (`A →`, `B →`, `C →`, `D →`), and all exit pipes are upward-emergence pipes (`↑ B`, `↑ C`, `↑ D`). Note `Game::handleInput` prioritizes Right over Down, so automated Xvfb scripts must release `Right` before pressing `Down`.
6. **Power-up block rule**: a `?` block with `flame_mushroom=true` spawns a Super Mushroom when the player is small and a Fire Flower when the player already has `SuperComponent`/`SuperFlameComponent`/`MegaComponent` (matching SMB). Every `?` block gets at least one explicit content bool set (`coins="true"` for coin blocks — `GameMap` gives nothing if all flags are false).
7. **Music and pipe sound**: only `assets/audio/music/01 - Super Mario Bros.mp3` exists, so all levels use `MusicId::SMB1_MAIN_THEME` (no underground track added). `assets/audio/sounds/smb_pipe.wav` is missing in the repo (known rough edge); generate a small deterministic retro pipe swoosh WAV via `scripts/generate_pipe_sound.py` and commit it, and guard `AudioManager` playback with `IsSoundValid`/`IsMusicValid`.
8. **Death/pit and end-of-sequence flow**: falling into a pit or dying from an enemy requests a reload of the **current** map from its default spawn (small Mario on respawn, score and coins carried over, power-up state reset to small). Unlimited retries (no lives counter). Warp arrivals and flag completions carry score, coins, and current power state. Completing a map with no `next_map` (World 1-3) fades to black and returns to `Menu`; choosing Play Game there starts the initial map again. Running `./mario_maker` with no CLI argument defaults to `../assets/maps/world_1_1.tmx` (fixes existing `std::string(nullptr)` UB when no argument is passed).
9. **Classic mushroom 1-3 lifts & moving platforms**: lifts (`MOVING_PLATFORM`) are kinematic solid objects driven by `LiftComponent`/`LiftSystem` with `axis` (`vertical`/`horizontal`), `range_tiles`, and `speed` (px per physics tick). All travel ranges are pre-verified against static solids.

## 4. Coordinates, TMX format, and tileset invariants

### 4.1 Units and coordinate conversion

- TMX `tilewidth="16" tileheight="16"`. Game world pixels have origin top-left, y down, with `GAME_TILE_SIZE = 32`.
- **One TMX tile index unit equals one game tile index unit**: TMX column `c` (`x_tmx = c*16`) maps to game x `c*32` (`round(x_tmx*2/32)*32`), and TMX row `r` maps to game y `r*32`. TMX map dimensions `W x H` in 16px tiles equal game tile-grid dimensions `W x H` in 32px tiles (`getPixelWidth() = W*32`, `getPixelHeight() = H*32`).
- Map properties `spawn_mario_x` / `spawn_mario_y` are multiplied by **32** directly in `Game::initPlayers` — they are **game tile indices equal to TMX tile indices**, NOT TMX pixel coordinates. A player spawned at `(sx, sy)` has AABB `{sx*32, sy*32, 32, 32}` and bottom `(sy+1)*32`.
  - Player standing on ground row 13 -> `spawn_mario_y = 12` (bottom = `13*32`).
- Map property `camera_regions` (optional string): semicolon-separated playable rectangles in tile units, `"xTile,yTile,wTiles,hTiles;..."`. `GameMap::loadProperties` parses each entry into game pixels `{x*32, y*32, w*32, h*32}` on `MapPropertiesComponent::cameraRegions` (default empty). Per-map values:
  - `world_1_1.tmx`: `0,0,211,15;48,15,16,15` (overworld rows 0..14; bonus room cols 48..63 rows 15..29)
  - `world_1_2.tmx`: `0,0,16,15;0,17,192,13;157,0,35,15;96,30,16,15` (intro strip; underground rows 17..29; outdoor exit strip cols 157..191 rows 0..14; bonus B cols 96..111 rows 30..44)
  - `world_1_3.tmx`: `0,0,164,15` (whole 15-row band)
  Maps without the property keep the legacy full-map clamp.
- Standard object layers (`ground`, `pipes`, `bricks`, `question_block`, `square_brick`, `enemies`, `objects`) go through `GameMap::loadTileEntity`, which snaps `x,y` to 32px game grid and rounds sizes to multiples of 32 (`w_tmx` multiples of 16 give exact sizes; fix existing bug where height branch tested `AABB.width` instead of `AABB.height`).
- New **`portals`** object layer uses **exact `2x` scaling without 32px rounding**: `Rectangle{round(x*2), round(y*2), round(w*2), round(h*2)}`. All portal rects generated by our converter have even game-pixel offsets so they round-trip exactly through TMX coordinates (`tmx = game/2`, integers).
- Portal entities get ONLY `AABBComponent` + `PortalComponent` — **no `SolidComponent`, no `TileComponent`, no `TextureComponent`**. Unknown/non-portal non-standard object layers must not silently create solid walls.

### 4.2 Tile layers and background behavior

Emit only tile layers named `background` and `graphics` (other names leave `GameMap`'s `mapToLoad` uninitialized — also fix `GameMap` to initialize `mapToLoad = nullptr` and skip/warn on unknown tile layers).

- `background` GID `613` renders solid sky blue (`#63adff` in `tiles-2.png`) in `tiles-2.png`.
- `background` GID `0` draws nothing into the background chunk, and `Game::mainLoop` clears the screen with `ClearBackground({0,0,0})` (black) -> underground and exterior non-sky regions get clean black voids for free.
- `graphics` GID `0` is skipped by `MapRenderer`. Non-zero `graphics` cells with a valid `TileComponent+SolidComponent` entity bake into `graphics` chunks (unless entity has `TextureComponent` — dynamic bricks/`?` blocks draw from their `TextureComponent` each frame); `graphics` cells without a solid entity bake into `background` chunks as decoration (clouds, hills, bushes).
- `GameMap::getTexture(v)` looks up `tileset.getTiles()` entry with `tile.ID == v` and crops at `x = (v % 29)*16 - 16`, `y = (v/29)*16`. This formula is exact for every `v` not divisible by 29 (`v % 29 != 0`), and off by a column wrap for multiples of 29. **Do not change `GameMap::getTexture` crop math or `mapTextureTable_` keying** — all GIDs below are verified non-multiples of 29 and verified visually against `tiles-2.png`.

### 4.3 Verified `GameMap` tile GIDs (values `v` stored in CSV tile layers)

| Purpose | GID value(s) |
|---|---|
| Empty graphics / non-room background | `0` |
| Sky background (`background` layer) | `613` |
| Brown ground (`ground` layer) | `1` |
| Brown brick (`bricks` layer: `graphics = 0`, dynamic `BRICK` texture) | `0` in CSV |
| Brown hard/stair block (`square_brick`) | `30` |
| Cyan underground ground (`ground` layer) | `59` |
| Cyan underground brick (`square_brick` collider + graphics) | `60` |
| Cyan underground hard block (`square_brick`) | `88` |
| Question block (`question_block` layer: `graphics = 0`, dynamic animated texture) | `0` in CSV |
| Vertical pipe rim left/right | `233` / `234` |
| Vertical pipe body left/right | `262` / `263` |
| Horizontal left-mouth pipe (3 tiles wide): top row | `235, 236, 237` (2-wide uses `235, 236`) |
| Horizontal left-mouth pipe: bottom row | `264, 265, 266` (2-wide uses `264, 265`) |
| White cloud with light-blue shadow: top row left/mid/right | `581, 582, 583` |
| White cloud bottom row left/mid/right | `610, 611, 612` |
| Hill peak / left / mid / right / base-left / base-right | `242` / `241` / `270` / `243` / `271` / `272` |
| Bush small-left / mid / right | `273` / `274` / `275` |
| 1-3 mushroom canopy left / mid / right | `238` / `239` / `240` |
| 1-3 brown stem | `35` |

Pipe graphics are stamped from explicit `PIPE_SPECS` rectangles (so `pipe_cell` pixels from reference are cleared first), giving clean pipe visuals regardless of black/sky edge variants.

## 5. Architecture and component contracts

All new components live in `include/Components.h` (appended after existing structs; `ECS_TYPE_IMPLEMENTATION` already defined there).

### 5.1 `PortalComponent` (Task 1)

```cpp
struct PortalComponent {
    std::string id;                 // TMX prop "id" (unique per map)
    std::string targetPortalId;     // TMX prop "target_portal" ("" allowed for inter-map -> map default spawn)
    std::string targetMap;          // resolved absolute normalized path from "target_map", or "" for intra-map
    std::string direction = "down"; // TMX prop "direction": "down", "right", "left", "touch"
    bool trigger = true;            // TMX prop "trigger": false = destination-only marker
    std::string exitMode = "place"; // TMX prop "exit_mode": "emerge" or "place"
    std::string exitDirection = "up"; // TMX prop "exit_direction": "up", "down", "left", "right"
};

struct MapPropertiesComponent {
    std::string nextMap;            // resolved absolute path of map prop "next_map", or "" -> return to menu
    std::vector<Rectangle> cameraRegions; // parsed "camera_regions" rects in game pixels; default empty (keeps MapPropertiesComponent{""} aggregate-compatible)
};
```

`MapPropertiesComponent` is placed on one singleton entity created by `GameMap::loadMap` (via `loadProperties`). `resolveMapPath(currentMapPath, target)` (inline helper in `GameMap.h` or small pure header):
- `target` empty -> `""`.
- `target` relative (bare filename such as `"world_1_2.tmx"`, or a relative path such as `"../maps/foo.tmx"`) -> `parent_path(absolute(currentMapPath)) / target`, normalized lexically. Both cases resolve against the directory containing the current map, not the process working directory.
- `target` absolute -> `target`.
- Returns `std::filesystem::path` lexically normalized as a string (the base above is `std::filesystem::absolute(currentMapPath).lexically_normal().parent_path()`, so relative targets yield an absolute normalized path).
`GameMap` compares `targetMap` against resolved current map path; if equal, sets `PortalComponent.targetMap = ""` (intra-map). Same rule for `next_map` (`nextMap` only used by `FlagSystem` which just passes it to `TransitionRequestComponent`).

### 5.2 `TransitionRequestComponent` and submission helper (Task 2)

```cpp
struct TransitionRequestComponent {
    std::string targetMapPath;        // resolved target map (ignored when restartCurrentMap)
    std::string targetPortalId;       // "" -> target map default spawn
    bool restartCurrentMap = false;   // true -> reload current map (death/pit); targetMapPath/targetPortalId empty
};

inline void submitTransitionRequest(ECS::World* world, const TransitionRequestComponent& request);
```

`submitTransitionRequest` updates existing first `TransitionRequestComponent` (`assign` replaces value) or creates a new entity for it, coalescing repeated requests in one tick frame. `Game` polls for this component **outside `world_->tick`** so no world teardown ever happens inside an ECS system tick or synchronous event callback.

### 5.3 `PortalCooldownComponent` and `PortalTransitComponent` (Task 3)

```cpp
struct PortalCooldownComponent { int ticksRemaining = 40; };

struct PortalTransitComponent {
    enum class Phase { ENTERING, EXITING };
    Phase phase = Phase::ENTERING;
    int ticks = 0;
    int durationTicks = 20;
    Vector2 startPosition{0.0f, 0.0f};   // top-left for current phase
    Vector2 endPosition{0.0f, 0.0f};     // top-left target for current phase
    Vector2 originPosition{0.0f, 0.0f};  // player top-left before ENTERING (rollback)
    std::string targetPortalId;
    std::string targetMapPath;           // "" = intra-map; non-empty = inter-map
};
```

Pure helper functions in `PortalSystem.h`:
- `Rectangle computeArrivalPlayerRect(const AABBComponent& portalBox, const PortalComponent& portal, int playerWidth = GAME_TILE_SIZE, int playerHeight = GAME_TILE_SIZE)`:
  - `portal.exitMode == "emerge"` -> `bottom = portalBox.bottom()`, `centerX = portalBox.getCenterX()` -> `x = centerX - playerWidth/2.0f`, `y = bottom - playerHeight`.
  - otherwise (`"place"`) -> `x = portalBox.left()`, `y = portalBox.top()`.
- `bool matchesPortalInput(const std::string& direction, Command command, bool grounded)`:
  - `"down"` -> `command == Command::DUCK && grounded`
  - `"right"` -> `command == Command::MOVE_RIGHT`
  - `"left"` -> `command == Command::MOVE_LEFT`
  - `"touch"` -> `true`
  - else -> `false`
- `Vector2 portalTravelVector(const std::string& direction)`: `"down"` `(0,1)`, `"up"` `(0,-1)`, `"right"` `(1,0)`, `"left"` `(-1,0)`, `"touch"` `(0,0)`.

### 5.4 `LiftComponent`, `Object::Type`, `TextureId` additions

`Object::Type` append after `COIN` (preserves all existing enum values):
`CASTLE`, `MOVING_PLATFORM`.

`TextureId` append after `COIN_8` (preserves existing values):
`CASTLE_SMALL`, `LIFT_3`, `LIFT_4`.

`LiftComponent`:
- `std::string axis = "vertical";` (`"vertical"` or `"horizontal"`)
- `float rangePx = 96.0f;` (segment length from `origin` in direction `+axis`)
- `float speedPerTick = 0.8f;` (world px per physics tick)
- `float dir = 1.0f;` (`+1` or `-1`)
- `float travelled = 0.0f;` (current offset along segment in `[0, rangePx]`)
- `Vector2 origin{0.0f, 0.0f};` and `bool initialized = false;` (lazy-captured from AABB on first `LiftSystem` tick).

`DeadComponent` gains `int ticks = 0;` (was empty struct; existing `assign<DeadComponent>()` unchanged).

`CameraComponent` gains `bool snap = false;` (consumed by `CameraSystem`).

`MapPropertiesComponent` gains `std::vector<Rectangle> cameraRegions;` (default empty) parsed from the map property `camera_regions` (see §4.1). Shared inline helper `clampCameraTarget(Vector2 target, const Rectangle& playerRect, const std::vector<Rectangle>& regions, float screenW, float screenH, float mapW, float mapH)` in `include/systems/CameraSystem.h` (C++17, no ECS dependency beyond `Rectangle`/`Vector2`) implements per-region camera clamping; `CameraSystem` (snap and normal follow) and `Game::initWorld` pre-centering both call it. Selection: first region containing the player's AABB center (`playerRect.x + width/2`, `playerRect.y + height/2`); if none, fall back to the legacy full-map clamp `[half, mapSize-half]` per axis. Per-axis region clamp: if region extent >= screen extent, clamp target center into `[regionStart + half, regionStart + extent - half]`; otherwise align to `half` when the region starts at map start (`<= 0`), align to `mapSize - half` when it reaches map end (`>= mapSize`), else center on the region midpoint.

## 6. Portal mechanics (intra-map and inter-map)

### 6.1 Trigger detection (`PortalSystem`)

`PortalSystem` is registered after `TileSystem` and `PlayerLifecycleSystem` and before `TimerSystem` (so `BottomCollisionComponent` from the current tick's `PhysicSystem` is available; `PlayerSystem` already consumed/cleared old tags earlier in the tick). Reads **only ECS state** (`CommandComponent::currentCommand_`, collision tags/components, `AABBComponent`, `CheckCollisionRecs`) — never Raylib keyboard calls — so it is fully unit-testable headlessly.

Player is eligible to start a portal when it has `PlayerComponent`, `AABBComponent`, `CommandComponent` with `enable == true`, and does **not** have `PortalTransitComponent`, `PortalCooldownComponent`, `FrozenComponent` (transformation/death freeze), `DeadComponent`. For each portal entity (`PortalComponent, AABBComponent`) with `trigger == true`, trigger requires both:
- `CheckCollisionRecs(playerBox, portalBox)`, and
- `matchesPortalInput(portal.direction, cmd->currentCommand_, player->has<BottomCollisionComponent>())`.

Only one trigger may start per player per tick.

### 6.2 In-world pipe sequence (`PortalSystem`)

`startEntrance(player, entrance, resolvedTargetMap)`:
- Records `PortalTransitComponent` (`phase = ENTERING`, `durationTicks = ENTER_TICKS = 40`, `originPosition` = current AABB top-left, `startPosition` = same, `endPosition = start + portalTravelVector(entrance.direction)*48.0f`, `targetPortalId = entrance.targetPortalId`, `targetMapPath = resolvedTargetMap`).
- Disables input (`CommandComponent.enable = false`, `setNullCommand()`), removes `SolidComponent` and `GravityComponent` (so `PhysicSystem` neither moves nor collides the player), zeroes `KineticComponent` (`speedX_ = speedY_ = accX_ = accY_ = 0`).
- Emits `SoundEvent(SoundId::PIPE_TRAVERSAL)` via `player->getWorld()->emit`.
- Invincibility (§12.6): `PortalSystem::isTriggeringPortal(world, player)` shares the trigger predicate; `PhysicSystem` suppresses enemy collision events and `PlayerSystem::receive(EnemyCollisionEvent)` returns early while the player has `PortalTransitComponent` or is triggering a portal. Inter-map fades freeze world ticks entirely, so no enemy damage can occur during fade-out/load/fade-in.

While `PortalTransitComponent` is attached, `PortalSystem` zeroes `KineticComponent` velocities/accelerations every tick (runs after `PhysicSystem` so it owns final AABB position) and lerps top-left by `min(1, (ticks+1)/durationTicks)`. On `ENTERING` completion:
- `targetMapPath` **non-empty (inter-map)**: call `submitTransitionRequest(world, {targetMapPath, targetPortalId, false})`, remove `PortalTransitComponent`, leave player input disabled and non-solid at pipe interior. Player stays still during fade-out; `Game` loads the new map at peak black.
- `targetMapPath` **empty (intra-map)**: look up `targetPortalId` among `PortalComponent` entities in `world`:
  - Found -> `startExit(player, destBox, *destPortal)`:
    - `exitMode == "place"`: immediately set player AABB top-left to `computeArrivalPlayerRect` and call `restorePlayerAfterExit`.
    - `exitMode == "emerge"`: compute `end = computeArrivalPlayerRect(destBox, dest, playerW, playerH)`; set `start = end - portalTravelVector(dest.exitDirection)*48.0f`; position player at `start` (inside pipe shaft), attach `EXITING` `PortalTransitComponent` with `durationTicks = EMERGE_TICKS = 48`. On completion snap to exact `end` and `restorePlayerAfterExit`.
  - Not found -> log `Log::warn`, rollback AABB to `originPosition`, call `restorePlayerAfterExit` (input restored, `Solid`/`Gravity` restored, cooldown set so held keys cannot ping-pong).

`restorePlayerAfterExit` zeroes `KineticComponent`, ensures `SolidComponent` and `GravityComponent` are assigned (`assign` on existing replaces value), sets `CommandComponent.enable = true` and `setNullCommand()`, removes `PortalTransitComponent` if present, and assigns `PortalCooldownComponent(40)`.

**Pipe occlusion comes free from draw order**: static pipe tiles are baked into `MapRenderer`'s `graphicsChunks_`, which `Game::render` draws **after** `textureRenderer->renderTextureEntities` (Mario) and `objectRenderer->render`. Mario sliding down behind a pipe mouth or rising up from inside a 2-tile-wide pipe shaft is naturally covered by the pipe sprite.

Safety rule for all new systems: never call `remove<T>` on component type `T` or `world->create()/destroy()` inside `world->each<T>()` iteration — collect pointers into a `std::vector` and apply mutations after the loop.

### 6.3 Inter-map transitions (`Game` + `LevelTransitionController`)

Pure state machine `LevelTransitionController` (`include/LevelTransition.h`, `src/LevelTransition.cpp`, no Raylib drawing or ECS):
- `enum class LevelTransitionPhase { IDLE, FADE_OUT, FADE_IN };`
- `struct LevelTransitionRequest { std::string mapPath; std::string portalId; bool restartCurrent = false; };`
- Phases: `request` (only when `IDLE`) -> `FADE_OUT` (`fadeAlpha` 0 -> 1 over `fadeSeconds_`, default `0.35f`). `update(dt)` advances timer. `consumeLoadTrigger()` returns true exactly once when `FADE_OUT` timer reaches `fadeSeconds_`. `notifyLoadComplete()` switches to `FADE_IN` (`fadeAlpha` 1 -> 0); when timer reaches duration returns to `IDLE` (`isActive() == false`, `isWorldFrozen() == false`).

In `Game::mainLoop`:
- World fixed-step ticking and `handleInput` run only when `!transition_.isWorldFrozen()`. While frozen `lag` is clamped to 0 to avoid catch-up spirals.
- After ticks, when `!transition_.isActive()`, `pollTransitionRequest()` reads `world_->findFirst<TransitionRequestComponent>()`, fills a `LevelTransitionRequest` (`restartCurrentMap` -> `mapPath = currentMapPath_`, `portalId = ""`, `restartCurrent = true`; otherwise `mapPath = tc->targetMapPath`, `portalId = tc->targetPortalId`), destroys that request entity via `world_->destroy(entity)` (deferred — outside tick loop, safe), and calls `transition_.request(req)`.
- After `EndDrawing()` (or between frames before next draw), `transition_.update(elapsed)`; when `transition_.consumeLoadTrigger()` is true:
  - `captureProgressFromWorld(!req.restartCurrent)`: always copies coin/score `TextComponent` values into `progress_`; power flags copied only when `includePower` (`restartCurrent` passes false -> small Mario on death; flag/warp passes true -> power preserved). Power fields: `progress_.flame = includePower && p && p->has<SuperFlameComponent>()`, `progress_.super = includePower && p && !progress_.flame && p->has<SuperComponent>()`.
  - If `req.mapPath.empty() && !req.restartCurrent` -> log and set `run = false` (clean return to `Menu` without calling `notifyLoadComplete`).
  - Else call `loadLevel(req.mapPath, req.portalId)` -> on success `transition_.notifyLoadComplete()`; on failure log and set `run = false`.
- Fade overlay drawn in screen space after HUD and before `EndDrawing()`: `DrawRectangle(0, 0, screenWidth_, screenHeight_, Fade(BLACK, transition_.fadeAlpha()))` when active and alpha > 0.

`Game::loadLevel(mapPath, spawnPortalId)` and `unloadWorld()`:
- Unload order (`unloadWorld`): delete `mapRenderer` first (unloads chunk `RenderTexture2D`s; no longer unloads `GameMap` textures) -> `world_->destroyWorld()` and set `world_ = nullptr`, `soundSystem_ = nullptr` (world destructor unconfigures and destroys active systems including `SoundSystem` -> `AudioManager` unloads music/SFX while audio device is open) -> `delete pMap_` (destructor unloads map textures idempotently and frees arrays). Persistent renderers (`textureRenderer`, `enemiesRenderer`, `objectRenderer`, `textRenderer_`) stay alive across levels and are deleted in `~Game` (window/GL context still open because `Game` is stack-local inside `Menu::startGame`). Fix all previous `Game` leaks (`enemiesRenderer`, `objectRenderer`, `textRenderer_`, `pMap_`) and use `destroyWorld()` instead of `delete world_`. Remove dead recursive `mainLoop` restart block and `restartGame`/`restart`.
- `loadLevel` builds fresh: `world_ = ECS::World::createWorld()`, `pMap_ = new GameMap(mapPath)`, `pMap_->loadMap(world_)` (textures loaded in game; throws on unreadable map), `mapRenderer = new MapRenderer(pMap_, SMB1_TILESET_PATH)`, `currentMapPath_ = mapPath`, then `initWorld(spawnPortalId)`. Wrap body in `try/catch` (`const std::string&`, `const char*`, `const std::exception&`, `...`): on exception log `Log::error`, call `unloadWorld()`, set `run = false`, return `false` (never recurse on fallback, never leave half-built world rendering).
- `initWorld(spawnPortalId)` preserves exact initialization order invariant: `initPlayers(spawnPortalId)` -> camera entity (`CameraComponent` with `snap = !spawnPortalId.empty()`) -> `initIdsMap()` -> `mapRenderer->buildStaticCaches(world_)` -> `registerSystems()` -> `initTextEntities(progress_.score, progress_.coins)` (text entities before `new ScoreSystem`) -> `startMusic()`.
- `registerSystems` final tick order:
  1. `CameraSystem(screenW, screenH, pMap_->getPixelWidth(), pMap_->getPixelHeight())`
  2. `PlayerSystem`
  3. `LiftSystem` (before `PhysicSystem`: moves lifts & carries riders so Physic resolves contact this tick)
  4. `EnemySystem`
  5. `AnimationSystem`
  6. `IdsMapSystem`
  7. `PhysicSystem`
  8. `TileSystem`
  9. `PlayerLifecycleSystem`
  10. `PortalSystem`
  11. `TimerSystem`
  12. `FlagSystem` (**registered enabled**, never self-disables)
  13. `SoundSystem`
  (`ScoreSystem` registered in `initTextEntities` as today.)
- `initPlayers(spawnPortalId)`:
  - Default AABB `{spawnTile.x*32, spawnTile.y*32, 32, 32}` (preserves existing maps).
  - If `spawnPortalId` non-empty: find `PortalComponent` with matching `id` -> compute player height (`progress_.flame || progress_.super ? 64 : 32`), get `Rectangle r = computeArrivalPlayerRect(*box, *portal, 32, playerHeight)` -> use `(r.x, r.y)` as top-left and assign `PortalCooldownComponent(40)`. If id missing in target map: `Log::warn` and use default map spawn (never fail to spawn).
  - Apply power state before/after AABB: if `progress_.flame` -> set AABB height 64 preserving bottom, assign `SuperFlameComponent`, initial `TextureComponent(MARIO_FLAME_STAND)`; else if `progress_.super` -> height 64 preserving bottom, `SuperComponent`, `SUPER_MARIO_STAND` (matches `eatMushroom` end-state components). Otherwise default `MARIO_STAND`.
- `CameraSystem` reads `cameraRegions` from the singleton `MapPropertiesComponent` if present (`world->findFirst<MapPropertiesComponent>()`), else an empty list, and clamps through the shared `clampCameraTarget` helper: `snap` branch sets `target.x = playerAABB.getCenterX()`, `target.y = playerAABB.top()`, clamps via the helper (clamping before clearing flag so out-of-bounds never renders), sets `snap = false`, and skips normal follow for that tick; normal follow updates x/y then clamps via the same helper. `Game::initWorld` pre-centering also uses `clampCameraTarget` (no duplicated clamp bounds). Resulting framing: 1-1 overworld y center 208..272 (rows 2..14.99, flagpole ball visible, no black below ground), 1-1 bonus x centered on the room, 1-2 intro x fixed at 352 (viewport starts at map x=0, sky padding cols 16..21 visible), 1-2 underground y fixed at 752 (rows 17..29), 1-2 outdoor exit x 5376..5792 / y 208..272, 1-2 bonus B y 1168..1232 with x centered, 1-3 unchanged framing, and legacy maps without regions keep the old clamp. `defreezeCloseEnemies` still runs normally on warped positions.

### 6.4 `FlagSystem` completion flow

`FlagSystem` never calls `world->disableSystem(this)` / `enableSystem(this)`. (Existing code does this inside `World::tick`, which iterates `systems` by range-for iterator -> iterator-invalidation UB, and `~World` never destroys `disabledSystems` -> leak.)

- `FlagState` keeps `NONE, TAKING_FLAG_DOWN, WALKING_TO_CASTE` and adds `GREETING` and `DONE`. Fields initialized to nullptr; `bool active_ = false; int greetingTicks_ = 0; bool victoryAudioFinished_ = false; float castleDoorX_ = 0.0f; int dirToCastle_ = 1;`. Public `bool isActive() const` and `FlagState getState() const`.
- `receive(CollisionWithFinalPoleEvent)`:
  - If `active_` -> return (ignore repeat collisions). Validate player, pole, and AABBs; on missing player/AABB log error and return without freezing.
  - Set `active_ = true`, `state_ = TAKING_FLAG_DOWN`, `greetingTicks_ = 0`, `victoryAudioFinished_ = false`; remove pole `SolidComponent` immediately so repeated overlaps cannot re-fire pole event.
  - Store `winner_`, `finalPole_`, `winningFlag_` (nullable!), `flagPoleBottom_`. Find nearest `ObjectComponent` of type `Object::Type::CASTLE` with `castleAABB.left() > poleAABB.left()` -> `castleDoorX_ = castleAABB.getCenterX()`; fallback if none: `poleAABB.right() + 96.0f`. `dirToCastle_` from `poleDir` (`PoleComponent` null-safe: default `RIGHT` -> `+1`; `LEFT` -> `-1`).
  - Disable `winner` `CommandComponent` (`enable = false`), `sit = true`, `greet = false`, remove `GravityComponent`, freeze NPCs/cannons/grows as today (guarded null-safe).
  - Emit `SoundEvent(DOWN_THE_FLAG_POLE)`.
- `tick`: early return if `!active_ || !winner_`.
  - `TAKING_FLAG_DOWN`: move winner and `winningFlag_` (if non-null) down toward `flagPoleBottom_`. When flag (or winner if no flag) reaches bottom -> `state_ = GREETING`, `greetingTicks_ = 0`, `victoryAudioFinished_ = false`, `sit = false`, `greet = true` (hello/victory pose), ensure `GravityComponent`, zero kinetic velocity/acceleration, log `End-of-level: flag lowered, victory pose`, emit `SoundEvent(STAGE_CLEAR)` (which stops the main theme and plays the victory song).
  - `GREETING`: keep `sit = false`, `greet = true`; increment `greetingTicks_`; advance to `WALKING_TO_CASTE` (`greet = false`) only when `victoryAudioFinished_` is true (set by `receive(SoundFinishedEvent)` for `SoundId::STAGE_CLEAR`) or after `VICTORY_FALLBACK_TICKS = 900` ticks without audio completion (warning logged). `SoundSystem` tracks the `STAGE_CLEAR` sound and emits `SoundFinishedEvent{STAGE_CLEAR}` in its `tick` once `IsSoundPlaying` becomes false (or immediately if playback failed/was invalid).
  - `WALKING_TO_CASTE`: `greet = false`; move `winner` horizontally toward `castleDoorX_` at `2.0f` px/tick (`dirToCastle_`), zero horizontal `accX_`/`speedX_` (`Kinetic` present) and let gravity/Physic handle vertical ground contact (no old `y += 3` teleport hack). When moving right and `centerX >= castleDoorX_` (or left and `centerX <= castleDoorX_`): snap `setCenterX(castleDoorX_)`, zero `accX_`/`speedX_`, set `sit = false`, `greet = false`, `state_ = DONE`, `active_ = false`, read `MapPropertiesComponent.nextMap` (empty if absent) and immediately call `submitTransitionRequest(world, {nextMap, "", false})` (no fixed DONE delay; see §12.2).
  - `DONE`: no-op (sequence already completed).

`Game` consumes that `TransitionRequestComponent` just like inter-map pipe requests: with `next_map` non-empty -> fade out, `loadLevel(nextMap, "")` (fresh spawn, progress carried); with `next_map` empty (1-3 or standalone maps without `next_map`) -> fade out and return to `Menu`.

## 7. Lifts (moving platforms)

- Spawned from `objects` layer objects with `type="MOVING_PLATFORM"`, plus properties `axis` (`"vertical"`/`"horizontal"`, default `"vertical"`), `range_tiles` (int, default `3`; `rangePx = range_tiles * GAME_TILE_SIZE`), `speed` (float, game px per tick, default `0.8f`). Parsed in an order-independent pass over properties. Size from TMX rect: 3-tile lifts -> game `w=96, h=32` with `TextureId::LIFT_3`; 4-tile lifts -> game `w=128, h=32` with `TextureId::LIFT_4`.
- Components on lift: `AABBComponent`, `SolidComponent` (kept from object load), `ObjectComponent(MOVING_PLATFORM)`, `TextureComponent(LIFT_3|LIFT_4)`, `LiftComponent` — **no `KineticComponent`, no `GravityComponent`, no `TileComponent`, no `WalkComponent`**.
- Physics: `PhysicSystem::checkCollisionWithObject` gets `case Object::MOVING_PLATFORM: return false;`. Because lifts have `ObjectComponent + AABBComponent + SolidComponent + TextureComponent`, `PhysicSystem`'s player-vs-object loop already checks every lift against every player each tick without spatial-hash size limits (avoiding `getNeighborIds` 1x1/1x2/2x2 restrictions) and resolves solid Y/X contacts.
- `LiftSystem` (runs before `PhysicSystem`):
  - Skips if a `TransitionRequestComponent` is pending or lift has `FrozenComponent`.
  - Lazy-init `origin = AABB top-left`, `initialized = true` when `!initialized`.
  - Advances `travelled` by `dir * speedPerTick`, clamping into `[0, rangePx]` and flipping `dir` on hitting an endpoint (`0` or `rangePx`).
  - Computes actual applied delta `(dx, dy)` from `newTravelled - oldTravelled`.
  - Finds riders before moving lift: players (`PlayerComponent, AABBComponent`) without `PortalTransitComponent` or `FrozenComponent` with `bottom()` in `[liftTop - 6, liftTop + 6]` and horizontal overlap with `(liftLeft+2, liftRight-2)`. Moves lift AABB by `(dx, dy)` and moves each rider's AABB by the same `(dx, dy)` (mutating AABB values only — no component add/remove inside iteration).

`ObjectRenderer` draws `CASTLE_SMALL` (`{0,0,80,80}`), `LIFT_3` (`{0,80,48,8}`), `LIFT_4` (`{0,96,64,8}`) from a second texture `extrasAtlas_` (`../assets/tilesets/world1-objects.png`, loaded once in ctor with point filter, unloaded in dtor) using full source rect -> full AABB `DrawTexturePro` (no partial-source crop, 2x scale exact: 80->160, 48->96, 64->128, 16->32). Other `ObjectComponent` entities draw from `atlas_` as before.

Castle entities from `objects` `type="CASTLE"`: `ObjectComponent(CASTLE)`, `TextureComponent(CASTLE_SMALL)`, `remove<SolidComponent>()` (walk-through backdrop; door arrival handled by `FlagSystem`), AABB from TMX `x=col*16, y=128, w=80, h=80` -> game `{col*32, 256, 160, 160}` (bottom `416` = ground row 13 top).

## 8. Player pit/death lifecycle and power-up block rule

- `PhysicSystem::checkIfOutsideWorld`: skip entities with `PlayerComponent` (currently destroys player silently leaving camera/HUD stranded); non-players still destroyed outside map.
- `PlayerLifecycleSystem` (after `TileSystem`, before `PortalSystem`):
  - Reads map pixel height from static `IdsMapComponent` (`height_ * GAME_TILE_SIZE`; if absent, skip).
  - For each `PlayerComponent` with `AABBComponent`: if `aabb->top() > mapPixelHeight` -> `submitTransitionRequest(world, {"", "", true})`.
  - For each `DeadComponent, AABBComponent`: `ticks++`; if `ticks >= 200` or `aabb->top() > mapPixelHeight` -> `submitTransitionRequest(world, {"", "", true})`.
  - Result: fade-out to black and reload current map from default spawn (`restartCurrent = true` -> `Game` reloads `currentMapPath_` and resets power state via `captureProgressFromWorld(false)`). `PlayerSystem`'s existing 100-tick `TimerComponent` death hop runs as today before the 200-tick restart.
- `TileSystem` `manageBounceComponents` for `flameMushroom`: look up `world->findFirst<PlayerComponent>()`; if player has `SuperComponent || SuperFlameComponent || MegaComponent` call `spawnFlameMushroom`, else call `spawnSuperMarioMushroom` (including when no player found). `SECOND_PLAYER` is false; single-player assumption documented.
- **Lives and game over (§12.4)**: `GameRules::Progress` starts with `lives = 3`. Each `restartCurrentMap` request calls `GameRules::planLifeLoss` — lives decrement; with lives remaining the current map reloads from its default spawn (level start; no checkpoint system exists) as small Mario with score/coins preserved; on the last death lives reset to 3 and the first World 1 map (`world_1_1.tmx`, or the initial map for non-`world_1_*` sessions) loads fresh. Score and coins persist across every death and game over. The HUD displays `LIVES N` (`Text::Type::LIFE_COUNTER`), and `Game` draws a small real-time `FPS N` overlay top-right.

## 9. Level conversion pipeline

Two deterministic Python 3 scripts (stdlib only for logic/XML/PNG raw buffers; call ImageMagick `magick` — fallback `convert` — for raw `rgba` decoding and PNG encoding; no Pillow dependency). Paths for reference PNGs are repo-relative via `Path(__file__).resolve().parents[1]` so scripts work from any cwd. Output paths also anchored to repo root (and `--check` compares byte-for-byte against committed outputs without modifying files).

### 9.1 `scripts/build_world1_sprites.py` -> `assets/tilesets/world1-objects.png`

Extracts raw `rgba` pixels from reference PNGs and builds a `160x128` RGBA image with alpha 0 outside sprite rectangles (keyed colors set alpha=0), then encodes PNG via ImageMagick:
- `CASTLE_SMALL` at `(0, 0)` size `80x80`: crop `(3232, 128, 80, 80)` from `World 1-1.png`; alpha=0 for `#5c94fc` (pure sky; castle palette has no pure sky blue). Verified only 4 colors in this crop (`#c84c0c`, `#000000`, `#5c94fc`, `#fcbcb0`) — no cloud pixels.
- `LIFT_3` source placed at `(0, 80)` size `48x8` (drawn into 32px-tall AABB): crop `(880, 97, 48, 8)` from `World 1-3.png` (verified pure girder band, arrow starts at y=106 below crop); alpha=0 for `#5c94fc` sky. Source rect `{0, 80, 48, 8}`.
- `LIFT_4` source placed at `(0, 96)` size `64x8` (drawn into 32px-tall AABB): crop `(2224, 353, 64, 8)` from `World 1-2.png` (verified pure girder band, arrow starts at y=362 below crop); alpha=0 for `#000000` (black underground background and girder hole interiors -> see-through holes). Source rect `{0, 96, 64, 8}`.

All three draw via `DrawTexturePro` with `src = full cell rect` and `dst = aabb->collisionBox_` so the full source rect maps cleanly onto the AABB (castle 80->160, lift 48->96, 64->128 wide, lift height 8->32).

### 9.2 `scripts/convert_world1_maps.py` -> three `.tmx` files

Outputs:
- `assets/maps/world_1_1.tmx`: `width=211, height=30`, `spawn_mario_x=3`, `spawn_mario_y=12`, `next_map="world_1_2.tmx"`, `level_name="WORLD 1-1"`, `camera_regions="0,0,211,15;48,15,16,15"`.
- `assets/maps/world_1_2.tmx`: `width=192, height=45`, `spawn_mario_x=6`, `spawn_mario_y=12`, `next_map="world_1_3.tmx"`, `level_name="WORLD 1-2"`, `camera_regions="0,0,16,15;0,17,192,13;157,0,35,15;96,30,16,15"`. (`spawn_mario_x=6` puts Mario clear to the right of intro castle `x=0..160`.)
- `assets/maps/world_1_3.tmx`: `width=164, height=15`, `spawn_mario_x=6`, `spawn_mario_y=12`, no `next_map` (or empty -> `nextMap=""` -> return to menu), `level_name="WORLD 1-3"`, `camera_regions="0,0,164,15"`.

All three include inline `<tileset firstgid="1" name="mapTiles-2" tilewidth="16" tileheight="16" tilecount="812" columns="29"><image source="../tilesets/tiles-2.png" width="464" height="448"/></tileset>`, `<layer name="background">`, `<layer name="graphics">`, and object groups `ground`, `pipes`, `bricks`, `question_block`, `square_brick`, `enemies`, `objects`, `portals` (emit all groups, even if empty, for consistent Tiled editing). Tile data `encoding="csv"` formatted deterministically (e.g. one row per line, no trailing comma) and XML written via `xml.etree.ElementTree` with `ET.indent(root, space=" ")` + XML declaration.

#### 21-category classifier (sample coordinates in `(levelKey, col, row)`)

Samples read exact 16x16 RGB bytes from reference PNGs into `bytes -> category`. Assert no two categories share the same bytes and all unique tiles (exactly 120) are classified.

| Category | Sample `(level, x, y)` positions |
|---|---|
| `sky` | `(1-1,0,0)` |
| `cloud` | `(1-1,19,2),(20,2),(21,2),(19,3),(20,3),(21,3)` (first three top L/M/R, last three bottom L/M/R via `CLOUD_GIDS` dict) |
| `flagpole_part` | `(1-1,198,2),(197,3),(198,3),(198,4),(198,5)` -> skip in graphics |
| `qblock` | `(1-1,16,9),(1-2,10,24)` -> `question_block` object, gfx 0 |
| `brick_brown` | `(1-1,80,5)` -> `bricks` object, gfx 0 |
| `hard_brown` | `(1-1,188,5)` -> `square_brick` object, gfx `30` |
| `pipe_cell` | `(1-1,46,9),(47,9),(46,10),(47,10),(63,17),(61,26),(62,26),(63,26),(61,27),(62,27),(63,27)`, `(1-2,169,17),(109,24),(110,24),(10,11),(11,11),(12,11),(10,12),(11,12),(12,12)` -> gfx 0 before stamping pipe rects |
| `decor_hill_bush` | `(1-1,2,10),(1,11),(2,11),(3,11),(2,12),(3,12),(11,12),(12,12),(15,12)` (all in `1-1`) -> `HILL_BUSH_GIDS` `242,241,270,243,271,272,273,274,275` in that sample order |
| `castle_tile` | `(1-1,203,8),(203,9),(204,9),(205,9),(203,10),(204,11)` -> gfx 0 (clean castle sprite drawn over sky) |
| `ground_brown` | `(1-1,0,13)` -> `ground` collider, gfx `1` |
| `ground_cyan` | `(1-1,48,28)` -> `ground` collider, gfx `59` |
| `black_bg` | `(1-1,48,15)` -> background 0, gfx 0 |
| `separator_blue` | `(1-1,0,15)` -> background 0, gfx 0 |
| `cyan_brick` | `(1-1,48,17)` -> `square_brick` collider, gfx `60` |
| `hard_cyan` | `(1-2,23,24)` -> `square_brick` collider, gfx `88` |
| `coin` | `(1-1,53,20),(1-2,107,42),(1-3,37,2)` -> `objects` `COIN` object, gfx 0 |
| `lift_cell` | `(1-2,154,16),(155,16),(157,16),(142,22),(1-3,55,6),(56,6),(57,6),(88,8)` -> gfx 0 (lift objects draw moving sprite) |
| `canopy` | `(1-3,40,4),(41,4),(46,4)` -> `CANOPY_GIDS` `238,239,240`; `ground`/`square_brick` collider (solid top) |
| `stem` | `(1-3,41,5)` -> background decoration only (gfx `35`, pass-through: no collider; see §12.3) |
| `overlay_marker` | Sky: `(1-1,57,7),(58,7),(57,8),(58,8),(163,9),(164,9),(163,10),(164,10)`, `(1-2,160,10),(161,10),(9,11),(8,12),(9,12)`; black: `(1-1,49,17),(50,17),(59,26),(60,26),(59,27),(60,27)`, `(1-2,103,23),(104,23),(165,23),(103,24),(104,24),(115,24),(116,24),(165,24),(115,25),(116,25),(97,32),(98,32),(108,41),(108,42)`, `(1-2,x,21)` for x=178..188, `(1-2,178,23),(182,23),(186,23)`, `(1-3,57,7)` -> skip (`gfx=0`, background per region) |
| `hidden_dashed` | `(1-1,64,8)` -> gfx 0 + explicit `question_block` at `(64,8)` with `one_up_mushroom` |

Sky-background predicate `is_sky_region(level, col, row)`:
- 1-1: `row < 15`
- 1-2: `row < 15 and (col <= 21 or col >= 157)` (cols 16..21 rows 0..14 are sky padding filling the right side of the 704px intro viewport; their graphics stay 0)
- 1-3: `row < 15` (always true for 15-row map)
In sky regions `background = 613` (and `cloud` GIDs kept in graphics); outside sky regions `background = 0`. For `sky`/`black_bg`/`separator_blue`/`overlay_marker`/`flagpole_part`/`castle_tile`/`coin`/`pipe_cell`/`lift_cell` base `graphics = 0` unless explicitly stamped.

Colliders are emitted as horizontal run-merged rectangles per row (fewer objects, exact 32px multiples in game):
- `ground` objects: `ground_brown`, `ground_cyan`, and `canopy` walkable cells (canopy cells also drawn in `graphics`).
- `square_brick` objects: `hard_brown` (gfx 30 already on graphics cells), `hard_cyan` (gfx 88), `cyan_brick` (gfx 60); 1-3 `stem` cells are **not** colliders (pass-through background decoration, see §12.3).
- `bricks` objects: one per `brick_brown` cell (`16x16` TMX; run-merging also fine and reduces object count — run-merge per row as well since contiguous brown bricks are separate 32px cells in game; verify `GameMap` handles width > 16 fine — yes `n = round(w/16)`, each 32px tile solid; breaking one brick destroys whole run object if run-merged! **Important**: because `BreakableComponent` breaks the whole entity, do **not** run-merge `bricks` — emit each brown brick as its own `16x16` object so one brick breaks at a time, like `map_1.tmx`!). Also emit `question_block` objects per cell (never merge question blocks).
- `pipes` objects: from explicit `PIPE_SPECS` below; each vertical pipe `(col, topRow, 2, h)` has AABB `w_tmx=32, h_tmx=h*16` (game width 64, height `h*32`), graphics stamped rim `233,234` on `topRow` and body `262,263` on rows below; each horizontal pipe `(col, topRow, w, 2)` graphics top `235,236,237` (or first `w` of that row), bottom `264,265,266`. `has_piranha_plant` bool on pipes per spec.
- Extra invisible room-seal `square_brick` colliders (with `graphics = 0` in their cells so they are completely invisible against black):
  - 1-1 bonus: col `63` rows `16..27` (one rect `x=63*16, y=16*16, w=16, h=12*16`), and ceiling row `16` cols `48..63` (`x=48*16, y=16*16, w=16*16, h=16`).
  - 1-2 bonus B: ceiling row `31` cols `96..111` (`x=96*16, y=31*16, w=16*16, h=16`), and right wall col `111` rows `32..40` (`x=111*16, y=32*16, w=16, h=9*16`) mirroring 1-1's col 63 bonus-wall seal.

#### Pipe and lift tables (game tile coordinates)

1-1 `PIPE_SPECS` (vertical: `(x, topY, w=2, h)`, `piranha` flag):
- `(28,11,2,2)` piranha=true
- `(38,10,2,3)` piranha=true
- `(46,9,2,4)` piranha=true
- `(57,9,2,4)` piranha=false (Pipe A bonus entrance)
- `(163,11,2,2)` piranha=false (overworld pipe B exit)
- `(179,11,2,2)` piranha=true
- Horizontal bonus exit: `(61,26,3,2)` piranha=false (mouth left game `MX = 61*32 = 1952`, rows 26..27, floor row 28).

1-2 `PIPE_SPECS`:
- Horizontal intro pipe A: `(10,11,2,2)` (cols 10..11, rows 11..12; mouth `MX = 10*32 = 320`) + vertical `(12,9,2,4)` piranha=false.
- Underground pipes: `(103,25,2,3)` (pipe B, piranha=false), `(109,24,2,4)` (middle shortcut pipe, piranha=false), `(115,26,2,2)` (pipe C exit pipe, piranha=false).
- Bonus B exit horizontal: `(109,41,3,2)` (cols 109..111, rows 41..42, floor row 43; `MX = 109*32 = 3488`, `MY = 41*32 = 1312`, `H = 64`).
- Pipe D underground assembly: horizontal `(166,23,2,2)` (mouth `MX = 166*32 = 5312`, `MY = 736`, `H = 64`) + vertical shaft `(168,17,2,8)`, both piranha=false.
- Outdoor exit pipe D: `(160,11,2,2)` piranha=false.
- Warp Zone pipes: `4` at `(178,25,2,3)`, `3` at `(182,25,2,3)`, `2` at `(186,25,2,3)`, all piranha=false.
All 1-2 `has_piranha_plant=false` (documented playability choice near tight warp mouths).

`LIFT_SPECS` (`(xTile, yTile, wTiles, axis, range_tiles, speed)` — all pre-verified 0 static solid overlap):
- 1-3 (`LIFT_3`, `wTiles=3`, AABB `96x32`):
  - `(55,6,3,"vertical",3,0.8)` (`↕` arrow in reference)
  - `(86,8,3,"horizontal",2,0.8)` (`↔` arrow)
  - `(94,9,3,"horizontal",2,0.8)` (`↔` arrow)
  - `(131,6,3,"horizontal",2,0.8)` (`↔` arrow)
- 1-2 (`LIFT_4`, `wTiles=4`, AABB `128x32`, all vertical `↕`):
  - `(139,22,4,"vertical",3,0.8)`
  - `(139,28,4,"vertical",2,0.8)`
  - `(154,16,4,"vertical",3,0.8)`
  - `(154,24,4,"vertical",2,0.8)`

#### Portal construction formulas (game pixel rects -> divide by 2 for TMX)

- `down_trigger(pxCol, pyTopRow)`: `{x: pxCol*32, y: pyTopRow*32 - 24, w: 64, h: 24}` (sits on pipe top; 0 solid overlap).
- `right_trigger(MX, MY, H)` for horizontal mouth at game left `MX`, top `MY`, height `H`: `{x: MX - 28, y: MY + 4, w: 40, h: H - 8}` (extends 28px outside mouth and 12px into mouth -> 0.30 solid overlap with pipe, overlaps flush-standing player by 28px).
- `emerge_marker(pxCol, pyTopRow)`: `{x: pxCol*32, y: pyTopRow*32 - 32, w: 64, h: 32}` (`bottom = pyTopRow*32` = pipe top; `trigger=false`, `exit_mode="emerge"`, `exit_direction="up"`).
- `place_marker(leftGameX, topGameY)`: `{x: leftGameX, y: topGameY, w: 32, h: 32}` (`trigger=false`, `exit_mode="place"`).

Portal connections table:

`world_1_1.tmx` (`target_map` omitted -> `""` intra-map on all):
| `id` | Geometry rect (game px) | `direction` | `trigger` | `target_portal` | `exit_mode` |
|---|---|---|---|---|---|
| `pipe_a_enter` | `down_trigger(57,9)` = `(1824,264,64,24)` | `down` | true | `bonus_a_land` | `place` |
| `bonus_a_land` | `place_marker(49*32, 18*32)` = `(1568,576,32,32)` | `down` | false | (empty) | `place` |
| `bonus_b_exit` | `right_trigger(61*32, 26*32, 64)` = `(1924,836,40,56)` | `right` | true | `overworld_b_exit_pipe` | `place` |
| `overworld_b_exit_pipe` | `emerge_marker(163,11)` = `(5216,320,64,32)` | `down` | false | (empty) | `emerge` |

`world_1_2.tmx`:
| `id` | Geometry rect (game px) | `direction` | `trigger` | `target_portal` | `target_map` | `exit_mode` |
|---|---|---|---|---|---|---|
| `pipe_a_enter` | `right_trigger(10*32,11*32,64)` = `(292,356,40,56)` | `right` | true | `under_a_land` | (empty, intra-map) | `place` |
| `under_a_land` | `place_marker(96,576)` = `(96,576,32,32)` | `down` | false | (empty) | | `place` |
| `pipe_b_enter` | `down_trigger(103,25)` = `(3296,776,64,24)` | `down` | true | `bonus_b_land` | (empty) | `place` |
| `bonus_b_land` | `place_marker(97*32,33*32)` = `(3104,1056,32,32)` | `down` | false | (empty) | | `place` |
| `bonus_b_c_exit` | `right_trigger(109*32,41*32,64)` = `(3460,1316,40,56)` | `right` | true | `under_c_exit_pipe` | (empty) | `place` |
| `under_c_exit_pipe` | `emerge_marker(115,26)` = `(3680,800,64,32)` | `down` | false | (empty) | | `emerge` |
| `pipe_d_enter` | `right_trigger(166*32,23*32,64)` = `(5284,740,40,56)` | `right` | true | `outdoor_d_exit_pipe` | (empty) | `place` |
| `outdoor_d_exit_pipe` | `emerge_marker(160,11)` = `(5120,320,64,32)` | `down` | false | (empty) | | `emerge` |
| `warp_zone_shortcut` | `down_trigger(109,24)` = `(3488,744,64,24)` | `down` | true | `warp_zone_land` | (empty) | `place` |
| `warp_zone_land` | `place_marker(180*32,26*32)` = `(5760,832,32,32)` | `down` | false | (empty) | | `place` |
| `warp_pipe_4` | `down_trigger(178,25)` = `(5696,776,64,24)` | `down` | true | `""` | `world_1_3.tmx` | `place` |
| `warp_pipe_3` | `down_trigger(182,25)` = `(5824,776,64,24)` | `down` | true | `""` | `world_1_3.tmx` | `place` |
| `warp_pipe_2` | `down_trigger(186,25)` = `(5952,776,64,24)` | `down` | true | `""` | `world_1_3.tmx` | `place` |

`world_1_3.tmx`: no intra-map portals needed (`portals` layer emitted empty; inter-map completion via flagpole/castle). (Optional inter-map warp not needed in 1-3.)

Note: every `PortalComponent` needs `target_portal` non-empty for `trigger=true` intra-map portals; for inter-map warp pipes `target_portal` is empty (`""`) -> `Game` uses destination default spawn. `PortalSystem` intra-map branch never runs when `targetMap` non-empty, so empty `targetPortalId` on inter-map portals is valid and never looked up locally.

#### `?` block contents, flagpoles, castles, enemies

- `?` block props (all bools explicit on `question_block` objects):
  - 1-1: `(21,9)` -> `super_mario_mushroom=true`; `(78,9)` -> `flame_mushroom=true`; `(64,8)` (from `hidden_dashed`) -> `one_up_mushroom=true`; all other 11 `qblock` cells -> `coins=true`. Total `question_block` objects = **14**. (Note: always write `<property name="coins" type="bool" value="true"/>` only on coin blocks; for power-up blocks set `coins=false` and chosen power bool `true` — explicit bool properties avoid `QuestionBlockComponent` defaults confusion.)
  - 1-2: 5 blocks at `(10..14,24)`: `(12,24)` -> `flame_mushroom=true` (mushroom when small, flower when big), other 4 -> `coins=true`. Total = **5**.
  - 1-3: `(59,10)` -> `flame_mushroom=true`. Total = **1**.
- Flagpoles (`objects` layer): `type=FINAL_FLAG_POLE`, `left=false`, TMX rect `x=poleCol*16, y=12*16, w=16, h=16` with `poleCol` = 198 (1-1), 179 (1-2 outdoor strip), 152 (1-3). In 1-2 the single underground world has flagpole only in the outdoor exit strip — `spawn` of `world_1_2` is in the intro strip (safe, far from pole).
- Castles (`objects` layer, `type=CASTLE`):
  - 1-1: `col=202` (end castle).
  - 1-2: `col=0` (intro decor) and `col=183` (end castle).
  - 1-3: `col=0` (start decor) and `col=157` (end castle).
  All at TMX `x=col*16, y=8*16, w=80, h=80` -> game AABB `{col*32, 256, 160, 160}`. Reference `castle_tile` graphics skipped so only clean sprite shows. `FlagSystem` picks castle right of pole -> in 1-2 picks col 183 (`183*32=5856`) not intro castle (`0`).
- Enemies (`enemies` layer, props `type` string, TMX object rect `x=col*16, y=row*16, w=16, h=16` where `row = surfaceRow - 1` for Goomba so bottom sits on surface top; for `KOOPA_TROOPA` same `row` works because `setEnemyType` shifts top up 16 and sets height 48 keeping bottom at `row*32 + 32 = surfaceRow*32`):
  - 1-1 curated `(col, surfaceRow=13, kind)` list (16/16 pre-verified clear & supported): Goombas at `22, 33, 41, 65, 73, 80, 92, 100, 118, 122, 125, 158, 167, 173`; Koopas at `(105,13)`, `(170,13)`. Total 16 walking enemies (+ 4 pipe piranhas -> 20 `EnemyComponent` entities).
  - 1-2 curated 15 (all `surfaceRow=28` on underground floor row 28, 15/15 pre-verified clear & supported): Goombas at `8, 14, 36, 43, 48, 62, 66, 74, 86, 94, 130, 148`; Koopas at `50, 70, 98`. Total 15 walking enemies. (Underground enemy `createEnemy` assigns `FrozenComponent` initially and `CameraSystem::defreezeCloseEnemies` unfreezes when near -> works in underground too.)
  - 1-3 algorithmic: canopy horizontal runs of width >= 4 (`11` runs found) -> for each run try candidate columns ordered by distance from run midpoint and place one enemy (alternating `KOOPA_TROOPA` every 3rd index, else `GOOMBA`) at first column whose full AABB has 0 solid overlap and solid support at `(col, topRow)`; assert >= 9 placed. Plus 2 curated ground Goombas on end island at `(132, surfaceRow=13)` and `(134, surfaceRow=13)` (verified sky above ground row 13).

#### Converter self-validations (fail non-zero with clear message)

1. Sample categories have no conflicting byte keys; `len(uniqueTiles) == 120` and `unclassified == 0`.
2. All portal `id`s unique per map; every `trigger=true` portal has non-empty `target_portal` OR non-empty `target_map`; every non-empty `target_portal` resolves to an existing portal `id` in the target map (intra or inter).
3. Every destination portal and default spawn point yields an arrival player AABB (`computeArrivalPlayerRect` mirrored in Python) with **0 px overlap** with static solid colliders (ground, square bricks, pipes, bricks, `?` blocks). For `emerge`, check the **player rect** (`width=32, height=32`), not the whole marker rect (marker rect overlaps pipe below? No — marker rect sits above pipe top so both are 0, but checking actual player rect is the true invariant).
4. Every `trigger=true` portal's `trigger` rect has static solid overlap `< 0.5` of trigger rect area (our values: 0.0 for down triggers, 0.3 for right triggers).
5. Every enemy spawn AABB has 0 overlap with static solids and solid support directly below its bottom row cell.
6. Every lift's swept AABB (17 samples along travel segment) has 0 overlap with static solids.
7. Every `question_block` has at least one true content flag; every `FINAL_FLAG_POLE` has `left=false` and an end `CASTLE` to its right with `bottom == 416` (1-1, 1-3) or matching outdoor ground row (`416` in 1-2 outdoor strip too — outdoor ground is also row 13 -> bottom `416`!).
8. Only `background`/`graphics` tile layers and known object groups emitted; all `portals` objects have no tile GIDs written into `graphics` at their rect cells unless part of intended background art (we set `graphics` from terrain tiles only — `portals` layer rects themselves never write `graphics`).
9. Every reference `pipe_cell` cell is covered either by a `PIPE_SPECS` footprint or by an `EXTRA_SEAL_RECTS` cell; invisible seal cells not covered by a pipe footprint must have `background=0` and `graphics=0` (so they never show as art).
10. `camera_regions` serializes and parses round-trip to positive, in-bounds rectangles (`x+w <= width`, `y+h <= height`); regions are pairwise non-overlapping; every default spawn point (and its player center), every portal rect center, and the flagpole center and base lie inside exactly one region.

### 9.3 Pipe sound generator

`scripts/generate_pipe_sound.py` (stdlib `wave`, `struct`, `math`) writes `assets/audio/sounds/smb_pipe.wav`: 22050 Hz, mono, 16-bit PCM, 0.32 s descending pure square-wave sweep (880 Hz -> 260 Hz) with a `(1 - t/T)^1.5` decay envelope (amplitude 0.25). There is no RNG and no noise layer (per the plan's explicit pure-math algorithm), so no `--seed` flag is needed; the output is byte-deterministic. `--check` byte-compares the committed WAV against the generated bytes. Commit both script and generated WAV.

## 10. Testing and verification strategy

### 10.1 Headless GoogleTest target

- Keep C++17 and headless rules: never call `InitWindow`, `InitAudioDevice`, `LoadTexture*`, `LoadSound*`, `LoadMusicStream*`, `LoadRenderTexture*` in tests. Never link `SoundSystem.cpp`, `AudioManager.cpp`, `Game.cpp`, `Menu.cpp`, or renderer `.cpp` files into `mario_maker_tests`.
- Extend `tests/CMakeLists.txt` explicit `LOGIC_SYSTEM_SOURCES` (never glob systems) with:
  - `src/systems/PortalSystem.cpp`
  - `src/systems/LiftSystem.cpp`
  - `src/systems/PlayerLifecycleSystem.cpp`
  - `src/systems/FlagSystem.cpp`
  - `src/systems/TileSystem.cpp`
  and add `src/GameMap.cpp`, `src/Log.cpp`, `src/LevelTransition.cpp` via a separate non-system list or appended sources. (`GameMap.cpp` references Raylib image/texture symbols in unused branches — `raylib` is already linked, satisfying the linker; runtime calls `loadMap(world, false)` which skips `loadMapTiles` and never touches GPU or `LoadImage`.)
- Add `target_compile_definitions(mario_maker_tests PRIVATE MARIO_MAKER_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")` so tests locate real TMX maps independent of CTest working directory. `WorldScope` from `tests/TestWorld.h` handles `world->destroyWorld()`. Declare any local event subscribers before `WorldScope`.
- Test suites to add:
  - `tests/test_gamemap.cpp`: `resolveMapPath` cases; synthetic TMX fixture in temp dir loaded via `loadMap(world, false)` (portal non-solid/non-tile, exact `*2` portal rect, `target_map` resolution & same-map -> `""`, `MapPropertiesComponent.nextMap`, `loadTextures=false` leaves texture table empty, repeated construct/load/destroy x5 clean); `CASTLE` and `MOVING_PLATFORM` `createObject` props order-independence and components.
  - `tests/test_flag.cpp`: multi-system world ticking without `disableSystem` mutation; flag lowering -> walk to `CASTLE` door -> `greet` -> `TransitionRequestComponent` with `nextMap`; null flag entity still completes; `nextMap=""` -> request with empty `targetMapPath` and `restartCurrentMap=false`; repeat `CollisionWithFinalPoleEvent` ignored while active.
  - `tests/test_portal.cpp`: `computeArrivalPlayerRect` (`emerge`/`place`, 32 vs 64 height), `matchesPortalInput`, `portalTravelVector`; trigger guards (cooldown, `trigger=false`, wrong command, airborne down press, `FrozenComponent`); intra-map `emerge` lands player bottom exactly on destination pipe top with physics/input restored and cooldown; intra-map `place` immediate placement; missing target rolls back to origin and restores input; inter-map posts `TransitionRequestComponent` and freezes player input without intra-world move; one `PhysicSystem` integration test landing on a real static pipe and pressing `DUCK`.
  - `tests/test_lift.cpp`: lift travel bounded in `[0, rangePx]` with direction flips; rider bottom stays glued to lift top across vertical travel; horizontal carry moves rider by exact lift `dx`; non-rider not carried; lift swept overlap / `PhysicSystem` landing on `MOVING_PLATFORM` (solid, no pass-through).
  - `tests/test_player_lifecycle.cpp`: `PhysicSystem::checkIfOutsideWorld` no longer destroys player below map (still destroys non-player body); pit fall submits `restartCurrentMap` transition; `DeadComponent` tick threshold submits restart; flame block gives `SUPER_MARIO_MUSHROOM` collectible to small player and `FLAME_MUSHROOM` collectible to super player.
  - `tests/test_level_transition.cpp`: full state machine, alpha curve, single-shot `consumeLoadTrigger`, `request` ignored while active, `restartCurrent` request field preserved.
  - `tests/test_camera.cpp`: add `snap` tests (teleport backward and into bonus room jumps target to player clamped to map bounds and clears `snap`; subsequent tick does not pan back) and per-region clamp tests (band clamp follow/snap, narrow interior centering, narrow left/right edge alignment, no-regions legacy fallback).
  - `tests/test_world1_maps.cpp`: loads real `world_1_1.tmx`, `world_1_2.tmx`, `world_1_3.tmx` headlessly and verifies dimensions, spawns, `nextMap`, flagpole/castle counts & sides, exact `?` block counts (`14`, `5`, `1`), exact coin object counts (`19`, `34`, `23`), enemy counts (`16` walking 1-1 + 4 piranhas = 20 `EnemyComponent`, `15` walking 1-2, `>= 11` walking 1-3), portal graph integrity (all intra targets exist and have `trigger=false`; all inter `target_map` files load and referenced non-empty `target_portal` ids exist), arrival AABB 0 static-solid overlap for all destination markers & default spawns, trigger solid overlap < 50%, and pipe piranha flags. Optionally register converter `--check` and `build_world1_sprites.py --check` as CTest tests via `find_package(Python3 COMPONENTS Interpreter QUIET)`.

### 10.2 Xvfb gameplay verification (`scripts/play_game.py`)

Use existing private-Xvfb driver (no desktop input; never `pkill`). Timing caveats from `scripts/README.md`: hold keys >= 120 ms, menu `Return` held 150 ms, release `Right` before `Up` or `Down`, pipe warp slides take ~0.45 s game time at ~100 ticks/s -> wait 1.5–2.5 s after holding key.

For flagpole/castle and pipe-entry E2E checks that would otherwise require long blind walks, generate temporary fixture TMX copies **inside `assets/maps/`** (so `../tilesets/tiles-2.png` and bare `world_1_*.tmx` relative paths resolve identically) named `_tmp_e2e_*.tmx`, modify only `spawn_mario_x`/`spawn_mario_y` (and recompute `next_map` unchanged — real map files untouched), run scenarios, then delete `_tmp_e2e_*.tmx` and confirm `git status --short` has no leftover fixtures.

Scenarios:
1. Boot default (no CLI map arg in direct smoke or `play_game.py` map 1-1) -> 1-1 renders blue sky, ground, pipes, clouds, `?` blocks, Mario visible at spawn, no crash in log.
2. 1-1 pipe A -> bonus room -> pipe B exit: fixture `_tmp_e2e_1_1_pipea.tmx` with `spawn_mario_x=57`, `spawn_mario_y=8` (standing on pipe A top `bottom = 9*32`). Hold `Down` 2 s -> screenshot in bonus room (cyan room + coins visible). Then scripted move right/drop to floor and hold `Right` into exit mouth -> screenshot back on overworld near pipe B (`x≈163`), verify log lines for portal begin/complete.
3. 1-1 flagpole/castle -> World 1-2 inter-map: fixture `_tmp_e2e_1_1_flag.tmx` spawned on clear ground a few tiles left of pole (computed clear col near 190–196 -> `spawn_mario_x` set there, `y=12`) -> hold Right into flagpole -> wait for flag down + walk to castle + fades (~8–10 s real time at 60 fps) -> screenshot shows 1-2 intro (sky, castle left, pipe A structure) and session log shows `world_1_2.tmx` map load + no crash. Repeat equivalent for 1-2 -> 1-3 and 1-3 -> Menu (`next_map` absent -> menu screen screenshot).
4. 1-2 intra-map pipe A and bonus round trip via default-spawn walk (`world_1_2.tmx` spawn x=6 -> pipe A mouth at game x=320 is 4 tiles right: hold Right briefly to mouth -> auto or hold Right triggers `right` mouth portal -> underground screenshot) and Warp Zone skip pipe (`_tmp_e2e_1_2_warp2.tmx` with spawn placed on top of pipe `2` at `(col=186, spawn_mario_y=24)` since pipe `2` top row 25 -> `spawn_mario_y=24` gives bottom `25*32` = pipe top) -> hold `Down` -> inter-map warp to `world_1_3.tmx` -> screenshot treetop level & log `world_1_3.tmx` loaded.
5. Inspect screenshots with `Read` tool and inspect session `game-session.log` for expected `Map loaded`, `Level loaded`, portal transitions, static cache counts, and absence of missing-texture warnings (`world1-objects.png`, `smb_pipe.wav` must not warn missing once generated).

## 11. Documentation updates

Update `README.md` (World 1 maps & default run command, pipe-entry controls, portal/castle/lift map layers & properties, how to regenerate maps/sprites/pipe sound scripts) and `AGENTS.md` (new systems & tick order, `FlagSystem` internal `active_` state replacing disable/enable mutation, `Game` `loadLevel`/`unloadWorld` lifecycle and ownership rules, `GameMap` `loadTextures` headless flag and `portals` layer non-solid behavior, `portals` properties & `next_map`/`target_map` path rules, updated Tests scope section, remove fixed rough-edge entries such as missing `smb_pipe.wav` and `Game` renderer/`pMap_` leaks).

## 12. PR #4 follow-up fixes (2026-12-25)

This section records the follow-up batch addressed on the same `feat/world-1-levels-portals` branch after PR #4 review.

### 12.1 Fire Mario brick breaking

- Fireballs (`FireBulletComponent`) break `BreakableComponent` bricks on contact from the side or top: `PhysicSystem::breakBrickWithFireball` destroys the brick, clears its static `IdsMapComponent` entry, emits `BreakEvent` (four debris entities + `BRICK_SMASH` sound via `TileSystem`), and destroys the fireball. Non-breakable solids are unaffected (the fireball bounces/dies as before).
- Fire/Super/Mega Mario also breaks breakable bricks by bumping from below (`checkIfBreakComponent`), now backed by the shared `breakBrick` helper.
- The 1×1 spatial neighbor lookup in `PhysicSystem::getNeighborIds` (static and kinetic-hash overloads) now uses the body center (`floor((left + width/2) / 32)`) and includes the body's own cell, so 16 px fireballs are not mis-located by left-edge rounding and cannot skip a brick they overlap.
- Regression tests: `tests/test_fireball.cpp` (shoot only with Flame power, side break, top break, Fire bump-from-below break, non-breakable unaffected).

### 12.2 Level-end victory sequence

- `SoundFinishedEvent { SoundId soundId; }` in `Events.h`. `AudioManager::playSound` returns whether a valid sound started and `AudioManager::isSoundPlaying` wraps `IsSoundPlaying`; `SoundSystem` tracks the `STAGE_CLEAR` victory song and emits `SoundFinishedEvent{STAGE_CLEAR}` once playback stops (or immediately when playback failed/invalid).
- `FlagSystem` state flow: `TAKING_FLAG_DOWN` -> on flag bottom `GREETING` (emits `STAGE_CLEAR`, restores gravity, sets `sit = false`, `greet = true` so `PlayerSystem` renders the GREET/hello pose) -> waits for `SoundFinishedEvent{STAGE_CLEAR}` (900-tick `VICTORY_FALLBACK_TICKS` fallback if no audio system/event arrives) -> `WALKING_TO_CASTE` (`greet = false`, 2 px/tick to the castle door) -> on arrival `DONE`, `active_ = false`, immediate `submitTransitionRequest({nextMap, "", false})`. The fixed 30-tick DONE wait is removed; the walk begins only after the victory song finishes.
- Xvfb evidence: 1-1 flag run shows `flag lowered, victory pose` at 7.52 s, `victory song finished` at 13.17 s (5.65 s, matching the 5.641 s `smb_stage_clear.wav`), `walking to castle` 13.19 s, `reached castle door` / `flag sequence complete` / `Transition requested` 14.26 s, and `world_1_2.tmx` loaded in place 14.76 s.
- Tests: `tests/test_flag.cpp` updated to emit `SoundFinishedEvent` after `GREETING`, plus `VictoryPoseWaitsForVictorySongBeforeWalkingToCastle` (pose holds across 100 ticks, wrong sound id ignored, walking/transition only after event) and `VictoryPoseFallsBackWhenNoAudioCompletionArrives`.

### 12.3 World 1-3 trunks are background/pass-through

- Ruling/interpretation: "trunks should be kind of background/pass-through, with only the top of the trunks solid" = `stem` cells render as background decoration (GID 35, no collider, walk-through) while `canopy` tops stay solid `ground` colliders and visible. This matches SMB 1-3 mushroom platforms.
- Converter: `stem` removed from `SQUARE_CATEGORIES`; `build_level` validates that no `stem` cell is in `solid_cells` and that every stem cell keeps graphics GID 35. `world_1_3.tmx` regenerated (`square_brick` colliders 81 -> 9, total colliders 103 -> 31; 1-1/1-2 byte-identical). Static caches for 1-3 now bake 369 background decorations (128 + 241 stems) and 221 static graphics tiles (was 128 / 462).
- Tests: `World1Maps.World13TrunksArePassThroughWhileCanopyTopsStaySolid` asserts canopy samples `(40,4),(41,4),(46,4)` are solid and stem samples `(41,5),(19,13),(19,14),(25,12)` are not; Xvfb screenshot `/tmp/pr4-trunk3/01-on-canopy.png` shows Mario standing on a canopy with trunks visible behind.

### 12.4 Lives, respawn, game over, accumulating points

- Ruling/interpretation: Mario starts with 3 lives (`GameRules::STARTING_LIVES = 3`). Losing a life respawns at the **current level's default spawn** (level start) as small Mario; the engine has no checkpoint system, so the user's "begin at the end of the current level / respawn/checkpoint or start" is implemented as the map's TMX default spawn. Score and coins persist and accumulate across every death and game over. On exhausting all lives (3rd death), lives reset to 3 and the game loads `world_1_1.tmx` in the initial map's directory when the session started on a `world_1_*` map (otherwise the initially opened map), with small Mario and retained score/coins.
- Implementation: `include/GameRules.h` + `src/GameRules.cpp` (`Progress`, `firstWorld1MapPath`, `planLifeLoss`); `Game::pollTransitionRequest` applies `planLifeLoss` for `restartCurrentMap` requests and logs `Life lost: gameOver=<0|1> livesRemaining=<n> targetMap=<path>`; `Game::initTextEntities` spawns a `LIFE_COUNTER` text (`TextRenderer` renders `LIVES N` at top-left, position 92,20); `Level loaded` logs `lives/score/coins`. Power state resets through the existing `captureProgressFromWorld(false)` path on restart/game over.
- Xvfb evidence: fixture `world_1_9_tmp.tmx` (spawn 20,12 next to a Goomba) logged `Life lost: gameOver=0 livesRemaining=2` (reload same map, `lives=2`), then `livesRemaining=1` (`lives=1`), then `gameOver=1 livesRemaining=3 targetMap=../assets/maps/world_1_1.tmx`, followed by `Level loaded: map=../assets/maps/world_1_1.tmx ... lives=3`; HUD screenshots `/tmp/pr4-lives/{02-lives2,03-lives1,04-gameover}.png` show `LIVES 1` and `LIVES 3` on 1-1.
- Tests: `tests/test_lives.cpp` (3 lives, 3->2->1 respawn current level preserving score/coins, third death game over resets lives and targets world_1_1, game over on 1-1 itself reloads 1-1, legacy initial map fallback, score/coins preserved).

### 12.5 Real-time FPS overlay

- `TextRenderer::renderFps(int fps)` draws a small `FPS N` label at the top-right (font size 12, right-aligned at `screenWidth - width - 8`, `y = 4`, with a translucent black backing for legibility over clouds). `Game::mainLoop` calls it after the HUD text and before the fade overlay. Screenshots `/tmp/pr4-hud/01-hud.png`, `/tmp/pr4-after-world_1_1` show `FPS 60`.

### 12.6 Pipe/world passage: slow slide and enemy invincibility

- Slower slides: `PortalSystem::ENTER_TICKS = 40`, `EMERGE_TICKS = 48` (was 20/24; 48 px at ~1.0-1.2 px per 100 Hz tick, ~0.40 s / ~0.48 s). Xvfb log: `Portal: entering` 3.29 s -> `Portal: arrived` 3.69 s (0.40 s). Mid-slide screenshot `/tmp/pr4-pipe/02-mid-slide.png` shows Mario partially inside the pipe.
- Invincibility (exact behavior): `PortalSystem::isTriggeringPortal(world, player)` shares the trigger predicate (eligible player, grounded/input match, overlapping a `trigger=true` portal). `PhysicSystem::playerIsPipeInvincible` is true while the player has `PortalTransitComponent` or is triggering a portal; `checkXEnemyCollision`/`checkYEnemyCollision` do not emit `EnemyCollisionEvent` and `PlayerSystem::receive(EnemyCollisionEvent)` returns early in the same conditions, so no shrink/death can occur on the trigger tick, during the enter slide, or during the emerge slide. Inter-map transitions additionally freeze all world ticks (`LevelTransitionController::isWorldFrozen`) across fade-out, load, and fade-in, so no enemy collision can run during transition fades; invincibility ends when `restorePlayerAfterExit` removes `PortalTransitComponent` (on arrival in the destination room/map, which has a 40-tick portal cooldown but normal enemy vulnerability). Collectibles are unaffected.
- Tests: `tests/test_portal.cpp` `SlowPipeSlideDurationsAndTriggerInvincibilityHelpers`, `TriggeringPredicateRequiresInputGroundOverlapAndEligibility`, `EnemyCollisionIsIgnoredWhileTriggeringOrInTransit` (trigger tick and transit ignore damage; after transit ends the same collision applies normal death).

### 12.7 Performance diagnostics and fixes

- `include/FrameProfiler.h` (header-only, unit-tested by `tests/test_frame_profiler.cpp`): per-frame phase timers, per-system tick times, frame-time avg/p50/p95/max, spike threshold (25 ms default), interval reset. `World::tick` (`ECS.h`) records each system duration into `World::lastSystemTickMs`.
- `Game::mainLoop` instruments input, simulation ticks, poll/music, `Game::render` sub-phases (background, entities, tile rects, enemies-under, objects, map graphics, enemies-over, score text), HUD, and `EndDrawing`. Every 5 s heartbeat logs: `Perf:` frame/tick summary; `Perf phases ms avg/max:`; `Perf systems us avg/max:` (Camera, Player, Lift, Enemy, Animation, IdsMap, Physic, Tile, Lifecycle, Portal, Timer, Flag, Sound, Score); `Perf entities:` counts and drawn/total chunks. Up to five `Perf spike:` lines per interval log frame ms, ticks, top system, camera/player position, entity count. Instrumentation is `steady_clock` around coarse phases/system ticks and logs only at the heartbeat.
- Fixes driven by the diagnostics:
  1. `SpacialHashMapComponent` (`Components.h`) now stores only populated cells in an `unordered_map<int, unordered_set<int>>`; `clear()` is O(active cells) instead of allocating/resetting all `width * height` cells (6,330 for 1-1, 8,640 for 1-2) every tick.
  2. `MapRenderer::drawChunks` culls chunks outside the camera view (visible world rect from `CameraComponent` target/offset/zoom) and exposes `backgroundChunkCount()/graphicsChunkCount()/lastDrawn*Chunks()`; `TextureRenderer::renderTileCollisionRect` no longer iterates all solid tiles unless `DEBUG` is defined.
  3. Root `CMakeLists.txt` defaults `CMAKE_BUILD_TYPE` to `Release` when unset.
- Measured results: pre-fix headless Mesa Xvfb baseline 1-1 `fps=17` (57.64 ms, loop avg 14.2 FPS) and 1-2 `fps=3` (358.68 ms, loop avg 3.4 FPS); post-fix both 1-1 and 1-2 run at `fps=60` (16.67 ms, loop avg 60.1 FPS) with chunks drawn `bg=1/7 gfx=1/7` (1-1) and `bg=1/12 gfx=1/12` (1-2), simulation ~0.5-0.65 ms/frame, per-system times sub-millisecond (logs `/tmp/pr4-after-world_1_1/game-session.log`, `/tmp/pr4-after-world_1_2/game-session.log`). On the user's desktop GPU session 1-1 previously averaged 43 FPS; the same fixes plus Release should hold the 60 FPS cap.
- Tests: `tests/test_frame_profiler.cpp`, `tests/test_spatial_map.cpp` (existing sparse-hash semantics retained and passing).
