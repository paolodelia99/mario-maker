# Mario Maker

A clone of mario maker made with no game engine, just with C++ and Raylib.

![img1](assets/readme/mario-maker-preview.gif)

The main architectural/design pattern used to build the game is the [ECS](https://en.wikipedia.org/wiki/Entity_component_system).

# Table of contents

- [Quick Start](#quick-start)
- [Libraries Used](#libraries-used)  
- [Creating your own map](#creating-your-own-map)
- [Regenerating World 1 assets](#regenerating-world-1-assets)
- [Tests](#tests)
- [Contributing](#Contributing)

# Quick start 

In order to compile and build the game, the project is provided with a `CMakeList.txt` file, so 
you just need to run:
    
    mkdir build && cd build
    cmake .. 

CMake defaults `CMAKE_BUILD_TYPE` to `Release` when it is not specified (the larger maps need optimized code to hold 60 FPS); pass `-DCMAKE_BUILD_TYPE=Debug` for an unoptimized debug build.

Additional args could be:

- `-G <Type_of_generator>`
  
If you're using **CLion** I've included the `./idea` folder, which can help you setting up and build the project.

## Run the game

From the build folder, running the game without an argument loads the default World 1-1 map:

    ./mario_maker

`path_map_to_load` is optional and is relative to the build folder. For example, to run another map explicitly:

    ./mario_maker ../assets/maps/world_1_2.tmx

Available maps in `assets/maps/` are:

- `world_1_1.tmx` (default), `world_1_2.tmx`, `world_1_3.tmx` - the World 1 sequence. Completing 1-1 (flagpole/castle) loads 1-2, completing 1-2 loads 1-3, and completing 1-3 returns to the menu. In 1-2, pipes lead to the underground bonus rooms, and the Warp Zone pipes skip to 1-3.
- `map_1.tmx`, `playground_world.tmx` - legacy maps.

Gameplay notes:

- **Lives**: Mario starts with 3 lives, shown as `LIVES N` in the HUD. Losing a life (enemy hit while small, or falling into a pit) reloads the current level from its default spawn as small Mario; score and coins are kept and accumulate across lives. On the last life the game resets to 3 lives and returns to the start of World 1-1 (or the initially opened map when it is not a `world_1_*` map).
- **Fire Mario**: fireballs break breakable bricks on contact, and Fire/Super/Mega Mario also breaks them by bumping from below.
- **Level end**: touching the flagpole plays the flagpole sound and lowers the flag; at the bottom the victory song plays while Mario does his hello/victory pose, and only after the song finishes does he automatically walk into the castle door and trigger the next level (or return to the menu after 1-3).
- **World 1-3 trees**: tree trunks are background decoration and pass-through; only the green canopy tops are solid platforms.
- **Pipes and transitions**: pipe entry/emerge slides are intentionally slow, and Mario is invincible to enemies while traversing a pipe and during level-transition fades.
- **HUD**: a small real-time `FPS` counter is drawn at the top-right of the screen during gameplay. Detailed frame/system timing diagnostics are written to the session log every 5 seconds (`Perf:` and `Perf spike:` lines).

## Commands

The first player's commands are:

  - `↑ ↓ ← →`: to move the player (`↑` is for jump)
  - `z` for shooting the fireball we mario is Flame mode
  - `left_shift` for sprinting
  - Pipe entry: stand on top of a vertical pipe and press/hold `↓`, or press/hold `→` against the mouth of a horizontal pipe. Release the other direction keys first so the movement input is clean.

The second player's commands are:

- `w a s d`: to move the player (`w` is for jump)
- `f` for shooting the fireball we mario is Flame

> For handling the second player I'm planning to use the joystick/gamepad, but for the time being, on linux 
> the Raylib's gamepad handler is not working.

# Libraries used

- [Raylib](https://github.com/raysan5/raylib) -  used as a framework to build the game (is install when running the `cmake`)
- [tmxlite](https://github.com/fallahn/tmxlite) - for parsing the txm file used for the map
- [rededev/ECS](https://github.com/redxdev/ECS) - an header only entity component system library (already included)

Since `rededev/ECS` is already included and `Raylib` (if it's not installed) is 
installed with cmake, the only library that you need to install is tmxlite.

## Installing txmlite

### Windows with MinGW

Download git repo:

    git clone https://github.com/fallahn/tmxlite.git
    
Then execute the following command in order to build the library:

    cd tmxlite && cd tmxlite && mkdir build && cd build
    
    # in the build folder run:
    
    cmake .. -G "MinGW Makefiles" 
    
After that, run as an admin the following command:

    mingw32-make clean && mingw32-make install

And now you should have installed the library, just make sure that you 
set the `-DTMXLITE_INCLUDE_DIR` variable when running the CMake file.

### Linux


After you download the repo, using the command listed above run

    cd tmxlite && mkdir build && cd build
    cmake ..
    sudo make install
    
After that you should be done.

# Creating your own map

The maps of the game are created using [Tiled](https://www.mapeditor.org/),
which is a 2d open source Map editor. The file format used for storing the map is .tmx, 
which is based on XML, is easy to understand, and allows multiple tilesets to be used in any map. 
The first thing to note is that the map is composed of layers,

![map_layers](assets/readme/map_layer.png)

which in this case are:

- a **Background layer**: the ***tile layer*** which contains all the tiles of the background of the level

![backgrounfd_layer](assets/readme/background_layer.png)

- a **Graphics layer**: the ***tile layer*** which contains the majority of the tiles (ground's tiles, bricks' tiles, 
  and so on) which are part of the levels

![graphics_layer](assets/readme/graphics_layer.PNG)

- an **Enemies layer**: the ***object layer*** which contains all the enemies, represented by their AABB( or more 
  simply their collision box), and their Type. Currently, the enemies implemented are:
  - GOOMBA
  - KOOPA_TROOPA
  - TARTOSSO
  - THWOMP_V (Thwomp with vertical movement)
  - THWOMP_V (Thwomp with horizontal movement)
  - PIRANHA_PLANT
  - BLACK_CANNON, which must have another property **bulletType** which is the 
  type of bullet its shoot. The values that bulletType can have are: B_BULLET_BILL, GOOMBA, SUPER_MUSHROOM, ONE_UP_MUSHROOM
  
  - While additional properties that can be added to enemies are:
    - isBig : **bool** make the enemy bigger
    - hasParachute: **bool** equip the enemy with a parachute (works only with the entities that have a Gravity Component)
    - left: **bool** property which make Vertical Thwomp go to the left
    
- an **Object layer**: the ***object layer*** which contains all the objects which are not present in the tileset, but 
they are present in the object tileset. Those objects may be, for example, the final flag pole, the various checkpoints, and 
others additional objects that can enrich the map.
- a **Pipe Layer**: the ***object layer*** wraps all the pipes which are present in the graphics layer making them collidable 
with the other game's entities. Additionally, they can have the bool prop `has_piranha_plant`, which when is true, it makes periodically
pop out the piranha plant from the pipe

![pipe layer](assets/readme/pipes_layers.PNG)

- a **Ground layer**: the ***object layer*** which wraps all the grounds tiles of the graphics layer, making them collidable entities. 
- a **Bricks layer**: the ***object layer*** which wraps all the brick tiles of the graphics layer, making them collidable entities.
- a **Square Bricks layer**: the ***object layer*** which wraps all the square bricks tiles of the graphics layer, making them collidable entities.
- a **Question Block layer**:  the ***object layer*** which wraps all the question mark tiles of the graphics layer, making them collidable entities.
The additional properties that an object, in this layer, can have are the following (explicit bool properties are recommended):
    - **coins**: bool prop which when is true means that the question mark block have a coin in it
    - **super_mario_mushroom**: bool prop which when is true means that the question mark block have the super mario mushroom in it
    - **flame_mushroom**: bool prop which when is true means that the question mark block have the flame mushroom/flower in it. If Mario is small when he hits the block it spawns a Super Mushroom; if he is already Super/Flame/Mega it spawns a Fire Flower
    - **mega_mushroom**: bool prop which when is true means that the question mark block have the mega mushroom in it
    - **one_up_mushroom** bool prop which when is true means that the question mark block have the one up mushroom in it
    
![coins layer](assets/readme/coins_layer.png)

- a **Portals layer** (`portals`): the ***object layer*** which describes pipe warps and inter-map warps. Portal objects are never solid, never drawn, and their TMX rectangles are scaled exactly by 2 to game pixels (they are not rounded to the 32 px tile grid). Each object can have these properties:
  - **id** (string, required, unique per map): portal identifier used as a warp target
  - **target_portal** (string): destination portal `id`. For an intra-map warp this must name another portal in the same map (normally a `trigger=false` destination marker). For an inter-map warp it may be empty to use the destination map's default spawn, or name a portal `id` in the target map
  - **target_map** (string, optional): target `.tmx` path for an inter-map warp. Empty means the same map. Relative paths resolve against the directory of the current map (a bare filename such as `world_1_3.tmx` or a path such as `../maps/other.tmx`); absolute paths are used as-is. If the resolved target equals the current map, it is treated as intra-map
  - **direction** (string): input that triggers the portal: `down` (default; requires standing on the ground and pressing/holding Down), `right` (press/hold Right), `left` (press/hold Left), or `touch` (any contact)
  - **trigger** (bool, default `true`): `false` marks a destination-only marker that is never re-triggered as an entrance
  - **exit_mode** (string, default `place`): `place` puts the player at the marker's top-left; `emerge` slides the player out of the destination pipe
  - **exit_direction** (string, default `up`): direction used by the `emerge` slide (`up`, `down`, `left`, `right`)
  
  Example pipes: a vertical pipe entrance uses a small `down` trigger sitting on the pipe top, a destination uses a `trigger=false` marker with `exit_mode=place` (for an interior warp) or `exit_mode=emerge` (to rise out of a pipe). Horizontal pipe mouths use a `right`/`left` trigger overlapping the mouth and an `emerge` marker with the matching exit direction.

- **Objects layer** additions for World 1:
  - `type=CASTLE`: non-solid walk-through castle backdrop; also used by the end-of-level flag sequence as the castle door target
  - `type=MOVING_PLATFORM`: solid moving lift. Properties: **axis** (`vertical` or `horizontal`, default `vertical`), **range_tiles** (int, default `3`, travel distance in tiles) and **speed** (float, default `0.8`, game pixels per physics tick). A 3-tile object (TMX 48x16) uses the 3-tile lift sprite; a 4-tile object (TMX 64x16) uses the 4-tile lift sprite
  - `type=FINAL_FLAG_POLE`: ends the level. Mario slides down the pole, plays the victory song in a hello/victory pose, then walks into the nearest `CASTLE` door (right, or left when `left=true`) and loads the map's `next_map`

The additional props that the map itself must have are:

- **spawn_mario_x**: the x coordinate (an **int**) of the position on the map where to spawn the first player (who is Mario) 
- **spawn_mario_y**: the y coordinate (an **int**) of the position on the map where to spawn the first player 
- **next_map** (optional, string): map to load after completing the flagpole/castle sequence. Relative paths resolve against the directory of the current map (same rules as `target_map`). When omitted or empty, completing the level returns to the main menu (as in `world_1_3.tmx`)
- **camera_regions** (optional, string): semicolon-separated playable rectangles in tile coordinates, `"xTile,yTile,wTiles,hTiles;..."` (e.g. `0,0,211,15;48,15,16,15`). The camera selects the first region containing the player's center and clamps the viewport to that region instead of the full map, so composite maps do not reveal adjacent rooms or void; narrow regions align to the map edge or center on the room. Maps without this property keep the full-map clamp

For those who don't know the (0, 0) position is the square at the top left, and the x increases by going on the right 
while y increases by going down.
So you have to choose the spawn position according to that coordinate system.

# Regenerating World 1 assets

The three World 1 maps, the extras sprite atlas (castle and lifts) and the pipe traversal sound are generated deterministically from the tracked reference images by Python 3 scripts (using ImageMagick `magick`, falling back to `convert`) and can be verified or regenerated from the repository root:

- `python3 scripts/convert_world1_maps.py` regenerates `assets/maps/world_1_1.tmx`, `assets/maps/world_1_2.tmx`, and `assets/maps/world_1_3.tmx` and runs the map validations. Add `--check` to validate and compare generated bytes against the committed maps without modifying any files.
- `python3 scripts/build_world1_sprites.py` regenerates `assets/tilesets/world1-objects.png` (castle and lift sprites). Add `--check` to verify the committed PNG matches the generated bytes.
- `python3 scripts/generate_pipe_sound.py` regenerates `assets/audio/sounds/smb_pipe.wav` (pipe traversal sound). Add `--check` to verify the committed WAV matches the generated bytes.

# Tests

The project has a headless GoogleTest suite plus CTest checks for the generated World 1 maps, sprites, and pipe sound. Tests never open a window, audio device, or GPU texture. Coverage includes fireball shooting and brick breaking (fireballs and Fire Mario bump), the flag victory pose/victory-song gating and fallback, slower pipe slides and enemy invincibility, World 1-3 pass-through trunks, lives/game-over rules (`GameRules`), and frame-profiler statistics. The `world1_tmx_converter_check`, `world1_sprites_check`, and `world1_pipe_sound_check` CTest checks are registered when Python 3 is found; the converter and sprite checks also require ImageMagick (`magick`, falling back to `convert`). From the repository root:

    cmake -S . -B build
    cmake --build build -j
    ctest --test-dir build --output-on-failure

Configure with `-DBUILD_TESTING=OFF` for a game-only build (skips GoogleTest and the test targets). If tmxlite is installed in a non-standard location, pass `-DTMXLITE_INCLUDE_DIR=... -DTMXLITE_LIBRARIES=...` at configure time.

# Contributing

Contributors are welcome! But before you do it check out the [guidelines](docs/CONTRIBUTING.md).

# Author

Paolo D'Elia

# License

MIT