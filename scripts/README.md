# Useful scripts for agents

Utility scripts for building, running, and visually verifying `mario_maker`
without touching the user's live desktop.

## Index

- [`scripts/play_game.py`](./play_game.py) — headless gameplay runs via private Xvfb + xdotool,
  screenshot capture, and clean process teardown (no desktop focus theft, no root/sudo).

## Prerequisites

- Python 3 and ImageMagick (`import` for window captures, `compare` for frame diffs).
- `Xvfb` (Arch package `xorg-server-xvfb`) and `xdotool`. `play_game.py` prefers binaries on
  system `PATH`; otherwise set `--tool-root` / `MM_TOOL_ROOT` to a directory containing
  `usr/bin/Xvfb`, `usr/bin/xdotool`, and `usr/lib`. On this machine a bundled fallback exists
  at `/tmp/gameplay-probe/root` and is used as a last resort (its `usr/lib` is prepended to
  `LD_LIBRARY_PATH` only for those non-system binaries).
- No `/tmp/assets` symlink or shared cwd is needed: each run creates a unique session dir
  under `--base-dir` / `MM_BASE_DIR` (default `/tmp/mario-maker-play`) with a `run/` cwd and
  an `assets` symlink pointing at this worktree's `assets/`.

Rootless package-unpack recipe (Arch Linux / Omarchy) into a local directory of your choice
(e.g. `DEST=/tmp/mm-tools`):

```bash
DEST=/tmp/mm-tools
mkdir -p "$DEST/pkgs" "$DEST/root"
cd "$DEST/pkgs"
# Check https://archlinux.org/packages/extra/x86_64/xdotool/json/ and
# https://archlinux.org/packages/extra/x86_64/xorg-server-xvfb/json/ for current filenames.
curl -sLO https://mirror.rackspace.com/archlinux/extra/os/x86_64/xdotool-4.20260303.1-1-x86_64.pkg.tar.zst
curl -sLO https://mirror.rackspace.com/archlinux/extra/os/x86_64/xorg-server-xvfb-26.1.0-4-x86_64.pkg.tar.zst
for p in *.pkg.tar.zst; do bsdtar -xf "$p" -C "$DEST/root"; done
# libxtst is already present on the system (also cached in /var/cache/pacman/pkg/).
```

Then invoke `play_game.py --tool-root "$DEST/root"` (or `MM_TOOL_ROOT="$DEST/root"`).

## Usage

Binary defaults to `--binary`, else `MM_BINARY`, else `<repo>/build/mario_maker`; pass an
explicit path if that default is not built. Paths below are relative to the worktree root.

```bash
# Built-in smoke sequence: menu -> Return (Play Game) -> walk right -> jump, 5 PNGs.
python3 scripts/play_game.py --binary /path/to/mario_maker --map map_1.tmx --out /tmp/mm-probe-1

# Via MM_BINARY (handy for a branch build).
MM_BINARY=/path/to/mario_maker python3 scripts/play_game.py --map map_1.tmx --out /tmp/mm-probe-2

# Custom timed actions via --actions:
python3 scripts/play_game.py --map map_1.tmx --out /tmp/mm-probe-3 \
  --actions "press Return 150; wait 2.5; down Right; wait 0.6; up Right; wait 0.2; shot moved.png; press Up 200; shot jump.png"

# Compare frames from bash (ImageMagick is installed; compare exits 1 when pixels differ):
compare -metric AE -fuzz 2% /tmp/mm-probe-1/02-spawn.png /tmp/mm-probe-1/03-right.png null:
```

Screenshots are exact **704x416** game frames (`import -window <wid>`) saved under `--out`,
alongside `game-session.log`. The driver launches the game with `MARIO_MAKER_LOG=1`, so
`game-session.log` is the complete session debug log mirrored to stderr (session header,
map load, atlas and static-cache counts, 5 s heartbeats, exit summary, plus Raylib/audio
warnings); it is not an empty stdout capture. PNGs can also be viewed directly with the
`Read` tool.

Displays are isolated by default: `--display` omitted auto-picks a free private display
(never reusing an existing X server, never touching live `DISPLAY=:0`) and window discovery
is scoped to the game's PID. Supplying `--display :NN` explicitly reuses that display if it
is already live, without killing the existing Xvfb on exit.

Action grammar (`--actions`, separated by `;` or newlines):

| Verb | Meaning |
|---|---|
| `press KEY [hold_ms]` | keydown, sleep `max(hold_ms, 60)` ms (default 120 ms; 60 ms floor), keyup, settle 150 ms |
| `down KEY` / `up KEY` | hold/release a key explicitly (combine Shift+Right, etc.) |
| `wait SECONDS` | sleep |
| `shot FILE.png` | save window capture into `--out` (or absolute path) |
| `quit` | cleanly exit game and Xvfb immediately |

Key names are xdotool/X11 names: `Return`, `Escape`, `Up`, `Down`, `Left`, `Right`,
`LeftShift`, `z`, `space`.

## Timing and gameplay caveats (learned from probing)

- **Hold keys >= 100–120 ms.** Menu uses `IsKeyReleased(KEY_UP/DOWN/ENTER)`
  (`src/Menu.cpp:40-42`) and game input polls `IsKeyDown` once per frame (60 FPS,
  16.7 ms). Default `xdotool key KEY` (press+release ~12 ms apart) is often swallowed
  between frames. Never rely on instant taps.
- **Do NOT pass `--window` to `xdotool key` for menus; use default XTEST.** `key --window`
  (XSendEvent) only worked unreliably, whereas `windowfocus` + `key`/`keydown`/`keyup`
  (XTEST) worked consistently. `windowactivate` fails on bare Xvfb (no WM supporting
  `_NET_ACTIVE_WINDOW`) — use `windowfocus --sync`, which is enough.
- **Jump vs. move-right priority.** `src/Game.cpp:192-195` sets `currentCommand` with an
  `if (Right) ... else if (Left) ... else if (Down) ... else if (Up)` chain. Holding
  `Right` and pressing `Up` together does **not** trigger the jump command — release
  `Right` before jumping (or press `Up` alone), then hold `Right` again after liftoff.
  In the air, movement momentum also carries Mario horizontally.
- **Spawn behavior on `playground_world.tmx`.** Mario wasn't visible at initial camera
  view on that map in our probes (enemies/ground rendered fine); `map_1.tmx` reliably
  shows small Mario at spawn next to the green pipe and responds cleanly to walk/jump.
- **Audio warnings are harmless.** `smb_pipe.wav` fails to open (known repo issue) and
  audio runs through PulseAudio fine; game logic is unaffected.
- **Never `pkill -f mario_maker`.** Other agents run concurrent instances; always kill
  by PID or let `GameSession.quit()` clean up its own child.
- **Do not inject keys on `DISPLAY=:0` with `wtype`/`xdotool` unless you intend to type
  into the user's live desktop.** Use this Xvfb-based driver instead.
