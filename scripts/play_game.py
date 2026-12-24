#!/usr/bin/env python3
"""Headless keyboard driver + screenshot tool for mario_maker (no root, no desktop focus theft).

Runs the game on an isolated Xvfb X11 server using Mesa llvmpipe (software OpenGL),
sends real XTEST keyboard events via xdotool, captures the exact 704x416 game window
with ImageMagick `import`, and cleanly terminates only the processes it started.

Works from any checkout/worktree: a temporary session directory is created under
--base-dir / MM_BASE_DIR (default /tmp/mario-maker-play) containing `run/` (the game's
cwd) and an `assets` symlink to this script's sibling `assets/` directory. Relative map
names still resolve via `../assets/maps/<name>` against the worktree's own assets.

Prerequisites: Python 3, ImageMagick (`import`), and Xvfb + xdotool (on PATH, in
--tool-root / MM_TOOL_ROOT/usr, or in the bundled /tmp/gameplay-probe/root).
See scripts/README.md for details.

CLI examples:
  # Run a built-in demo sequence on map_1 with default binary (<repo>/build/mario_maker)
  python3 scripts/play_game.py --map map_1.tmx --out /tmp/mm-run1

  # Custom timed actions (semicolon-separated):
  #   press KEY [hold_ms] | down KEY | up KEY | wait SECONDS | shot FILE.png | quit
  python3 scripts/play_game.py --map playground_world.tmx \\
      --out /tmp/mm-run2 \\
      --actions "press Return 150; wait 2.5; down Right; wait 0.6; up Right; wait 0.2; shot right.png; press Up 200; shot jump.png; quit"

  # Pick a specific binary (e.g. a freshly built branch binary):
  MM_BINARY=/path/to/mario_maker python3 scripts/play_game.py --map map_1.tmx

Also importable as a library: `from play_game import GameSession, ensure_xvfb`.
"""

import argparse
import contextlib
import fcntl
import os
import re
import shutil
import signal
import subprocess
import tempfile
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BASE_DIR = "/tmp/mario-maker-play"
BUNDLED_TOOL_ROOT = "/tmp/gameplay-probe/root"
DEFAULT_BINARY = str(REPO_ROOT / "build" / "mario_maker")


def get_base_dir(base_dir=None):
    """Resolve the root for temporary Xvfb work/logs and per-session run dirs."""
    return os.path.abspath(os.path.expanduser(
        base_dir or os.environ.get("MM_BASE_DIR") or DEFAULT_BASE_DIR))


def normalize_display_arg(display):
    """Return a stripped display string, or None when unset or whitespace-only."""
    if display is None:
        return None
    display = display.strip()
    return display or None


def is_live_local_zero_display(display):
    """Return True when display targets local X display 0 (e.g. :0, localhost:0).

    Remote hostnames other than localhost/unix are not treated as live local :0.
    """
    if not display:
        return False
    display = display.strip()
    if ":" not in display:
        return False
    host, _, remote = display.rpartition(":")
    if host.lower() not in ("", "localhost", "unix"):
        return False
    number = remote.split(".", 1)[0]
    return number.isdigit() and int(number) == 0


def discover_tools(tool_root=None):
    """Resolve Xvfb/xdotool paths: system PATH first, then --tool-root, then bundled root.

    Returns (paths, lib_dirs) where lib_dirs contains only non-system usr/lib paths
    that must be prepended to LD_LIBRARY_PATH.
    """
    roots = []
    explicit = tool_root or os.environ.get("MM_TOOL_ROOT")
    if explicit:
        roots.append(os.path.abspath(os.path.expanduser(explicit)))
    if os.path.isdir(os.path.join(BUNDLED_TOOL_ROOT, "usr/bin")):
        roots.append(BUNDLED_TOOL_ROOT)

    paths = {}
    lib_dirs = []
    for name in ("Xvfb", "xdotool"):
        found = shutil.which(name)
        if found:
            paths[name] = found
            continue
        for root in roots:
            candidate = os.path.join(root, "usr/bin", name)
            if os.path.isfile(candidate):
                paths[name] = candidate
                lib = os.path.join(root, "usr/lib")
                if os.path.isdir(lib) and lib not in lib_dirs:
                    lib_dirs.append(lib)
                break
    missing = [name for name in ("Xvfb", "xdotool") if name not in paths]
    if missing:
        raise RuntimeError(
            "Could not find " + ", ".join(missing) + " on PATH or in "
            "--tool-root/MM_TOOL_ROOT (expected <root>/usr/bin/...); see scripts/README.md")
    return paths, lib_dirs


def make_env(display, extra=None, lib_dirs=()):
    e = dict(os.environ)
    e["DISPLAY"] = display
    if lib_dirs:
        e["LD_LIBRARY_PATH"] = ":".join(lib_dirs) + (
            ":" + e["LD_LIBRARY_PATH"] if e.get("LD_LIBRARY_PATH") else "")
    e["LIBGL_ALWAYS_SOFTWARE"] = "1"
    if extra:
        e.update(extra)
    return e


def _run(cmd, display, lib_dirs=(), **kw):
    return subprocess.run(cmd, env=make_env(display, lib_dirs=lib_dirs),
                          capture_output=True, text=True, **kw)


def _display_live(display, tools, lib_dirs=()):
    """Return True if an X server is already accepting connections on display."""
    return subprocess.run([tools["xdotool"], "getdisplaygeometry"],
                          env=make_env(display, lib_dirs=lib_dirs),
                          capture_output=True).returncode == 0


def _display_has_owner(display, tools, lib_dirs=()):
    """Check X11 socket/lock files and liveness before claiming an auto-picked display."""
    num = display.lstrip(":")
    return (os.path.exists(f"/tmp/.X11-unix/X{num}")
            or os.path.exists(f"/tmp/.X{num}-lock")
            or _display_live(display, tools, lib_dirs))


@contextlib.contextmanager
def _display_pick_lock():
    """Serialize auto display picks across concurrent sessions, even with different base_dirs."""
    path = os.path.join(tempfile.gettempdir(), "mario-maker-xvfb-pick.lock")
    try:
        lock = open(path, "a+")
    except OSError:
        # Lock file unavailable: socket/lock checks and startup retries still guard races.
        yield
        return
    with lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX)
        except OSError:
            pass
        try:
            yield
        finally:
            try:
                fcntl.flock(lock, fcntl.LOCK_UN)
            except OSError:
                pass


def find_free_display(low=90, high=150):
    """Pick an X display number with no existing socket or lock file."""
    for n in range(low, high + 1):
        if not (os.path.exists(f"/tmp/.X11-unix/X{n}") or os.path.exists(f"/tmp/.X{n}-lock")):
            return f":{n}"
    raise RuntimeError("No free X display number in range")


def ensure_xvfb(display=None, base_dir=None, tool_root=None):
    """Start a private Xvfb, or reuse an explicitly requested live display.

    Returns (display, proc_or_None). Auto-picked displays are never reused, so two
    concurrent agents cannot share an Xvfb or inject keys into each other's windows.
    A reused Xvfb is returned with proc=None so the caller must not kill it.
    Never touches DISPLAY=:0.
    """
    tools, lib_dirs = discover_tools(tool_root)
    base_dir = get_base_dir(base_dir)
    os.makedirs(base_dir, exist_ok=True)
    display = normalize_display_arg(display)
    explicit = display is not None

    if explicit:
        if is_live_local_zero_display(display):
            raise RuntimeError(
                f"Refusing to inject into live DISPLAY=:0 (requested display {display!r}); "
                "use an auto-picked private display")
        if _display_live(display, tools, lib_dirs):
            return display, None  # explicitly reused; caller must NOT kill it

    max_attempts = 1 if explicit else 8
    last_log_path = None
    with _display_pick_lock():
        for _ in range(max_attempts):
            pick = display if explicit else find_free_display()
            if is_live_local_zero_display(pick):
                raise RuntimeError(
                    f"Refusing to inject into live DISPLAY=:0 (picked display {pick!r}); "
                    "use an auto-picked private display")
            if explicit:
                if _display_live(pick, tools, lib_dirs):
                    return pick, None  # became live between checks; caller must NOT kill it
            elif _display_has_owner(pick, tools, lib_dirs):
                continue  # another session claimed this candidate; try the next one

            log_path = os.path.join(base_dir, f"xvfb-{pick.lstrip(':')}-{os.getpid()}.log")
            last_log_path = log_path
            log = open(log_path, "w")
            try:
                proc = subprocess.Popen(
                    [tools["Xvfb"], pick, "-screen", "0", "1280x1024x24", "-nolisten", "tcp"],
                    env=make_env(pick, lib_dirs=lib_dirs), stdout=log, stderr=subprocess.STDOUT,
                    start_new_session=True,
                )
                for _ in range(50):
                    time.sleep(0.1)
                    if proc.poll() is not None:
                        if not explicit:
                            break  # lost the race to another Xvfb; retry next display
                        raise RuntimeError(
                            f"Xvfb exited early for {pick}; see {log_path}")
                    if _display_live(pick, tools, lib_dirs):
                        return pick, proc
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
                if explicit:
                    raise RuntimeError(
                        f"Xvfb did not become ready on {pick} in time; see {log_path}")
            finally:
                log.close()
    hint = f"; last log: {last_log_path}" if last_log_path else ""
    count = 1 if explicit else 8
    noun = "candidate" if explicit else "display candidates"
    raise RuntimeError(f"Could not start a private Xvfb after {count} {noun}{hint}")


class GameSession:
    """One running mario_maker process on a private Xvfb display."""

    def __init__(self, map_name="map_1.tmx", out_dir=None, binary=None, display=None,
                 base_dir=None, tool_root=None):
        self.base_dir = get_base_dir(base_dir)
        os.makedirs(self.base_dir, exist_ok=True)
        self.tools, self.lib_dirs = discover_tools(tool_root)
        self.display, self.xvfb_proc = ensure_xvfb(display, self.base_dir, tool_root)
        self.binary = os.path.abspath(os.path.expanduser(
            binary or os.environ.get("MM_BINARY") or DEFAULT_BINARY))
        self.out_dir = os.path.abspath(out_dir or self.base_dir)
        os.makedirs(self.out_dir, exist_ok=True)
        self.proc = None
        self.log_file = None
        self.wid = None
        self.session_dir = None

        try:
            if not os.path.isfile(self.binary):
                raise RuntimeError(
                    f"mario_maker binary not found: {self.binary}. "
                    "Build the project or pass --binary / set MM_BINARY")
            self.session_dir = tempfile.mkdtemp(prefix="session-", dir=self.base_dir)
            run_dir = os.path.join(self.session_dir, "run")
            os.makedirs(run_dir, exist_ok=True)
            # Game loads ../assets/... relative to cwd; resolve to this worktree's assets.
            os.symlink(str(REPO_ROOT / "assets"), os.path.join(self.session_dir, "assets"))

            self.log_file = open(os.path.join(self.out_dir, "game-session.log"), "w")
            # Map names like 'map_1.tmx' resolve via ../assets/maps/<name>; absolute paths pass through.
            map_arg = (map_name if os.path.isabs(map_name)
                       else f"../assets/maps/{map_name}")
            # MARIO_MAKER_LOG=1 mirrors the session debug log to stderr so it survives
            # deletion of session_dir (and captures Raylib/audio warnings) in game-session.log.
            self.proc = subprocess.Popen(
                [self.binary, map_arg],
                cwd=run_dir,
                env=make_env(self.display, extra={"MARIO_MAKER_LOG": "1"},
                             lib_dirs=self.lib_dirs),
                stdout=self.log_file, stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            deadline = time.time() + 25
            while time.time() < deadline:
                if self.proc.poll() is not None:
                    raise RuntimeError(f"game exited early with code {self.proc.returncode}")
                res = self._xd("search", "--all", "--pid", str(self.proc.pid),
                               "--name", "Mario Maker")
                ids = [x for x in res.stdout.split() if x.strip()]
                if ids:
                    self.wid = ids[0]
                    break
                # Fallback if --pid is unsupported by the X server: only accept a
                # window whose _NET_WM_PID matches our own game process.
                res = self._xd("search", "--name", "Mario Maker")
                for wid in res.stdout.split():
                    if self._xd("getwindowpid", wid).stdout.strip() == str(self.proc.pid):
                        self.wid = wid
                        break
                if self.wid:
                    break
                time.sleep(0.25)
            if not self.wid:
                raise RuntimeError("Mario Maker window not found within 25s")
            # windowactivate fails without a WM; windowfocus (XSetInputFocus) is sufficient.
            self._xd("windowfocus", "--sync", self.wid)
            time.sleep(0.8)  # allow fonts/textures and first frames to settle
        except Exception:
            self.quit()
            raise

    def _xd(self, *args):
        return _run([self.tools["xdotool"], *args], self.display, lib_dirs=self.lib_dirs)

    def press(self, key, hold_ms=120):
        """Tap a key with a real hold (60 ms floor) so Raylib's per-frame checks see it."""
        self._xd("windowfocus", "--sync", self.wid)
        self._xd("keydown", key)
        time.sleep(max(hold_ms, 60) / 1000.0)
        self._xd("keyup", key)
        time.sleep(0.15)

    def keydown(self, key):
        self._xd("windowfocus", "--sync", self.wid)
        self._xd("keydown", key)

    def keyup(self, key):
        self._xd("keyup", key)

    def wait(self, seconds):
        time.sleep(seconds)

    def shot(self, name):
        path = name if os.path.isabs(name) else os.path.join(self.out_dir, name)
        subprocess.run(["import", "-window", self.wid, path],
                       env=make_env(self.display, lib_dirs=self.lib_dirs), check=True)
        return path

    def run_actions(self, spec):
        """Execute a semicolon/newline separated action string.

        Verbs: press KEY [hold_ms], down KEY, up KEY, wait SECONDS, shot FILE.png, quit
        """
        for raw in re.split(r"[;\n]+", spec):
            parts = raw.strip().split()
            if not parts:
                continue
            verb = parts[0].lower()
            if verb == "press":
                hold = int(float(parts[2])) if len(parts) > 2 else 120
                self.press(parts[1], hold)
            elif verb == "down":
                self.keydown(parts[1])
            elif verb == "up":
                self.keyup(parts[1])
            elif verb == "wait":
                self.wait(float(parts[1]))
            elif verb == "shot":
                self.shot(parts[1])
            elif verb == "quit":
                self.quit()
                return
            else:
                raise ValueError(f"Unknown action verb: {raw!r}")

    def quit(self):
        """ESC from Game returns to Menu; second ESC exits Menu. Fallback SIGTERM -> SIGKILL.

        Removes this session's temporary workdir only after child processes are gone,
        leaving --out screenshots and game-session.log intact.
        """
        if self.proc is not None and self.proc.poll() is None:
            try:
                if self.wid:
                    self.press("Escape", 120)
                    time.sleep(0.8)
                    self.press("Escape", 120)
            except Exception:
                pass
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(self.proc.pid, signal.SIGTERM)
                except ProcessLookupError:
                    pass
                try:
                    self.proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    try:
                        os.killpg(self.proc.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                    self.proc.wait()
        if self.log_file:
            self.log_file.close()
            self.log_file = None
        if self.xvfb_proc is not None and self.xvfb_proc.poll() is None:
            self.xvfb_proc.terminate()
            try:
                self.xvfb_proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.xvfb_proc.kill()
                self.xvfb_proc.wait()
        if self.session_dir is not None:
            shutil.rmtree(self.session_dir, ignore_errors=True)
            self.session_dir = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.quit()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--map", default="map_1.tmx", help="Map filename in assets/maps (default map_1.tmx) or absolute .tmx path")
    ap.add_argument("--binary", default=None, help="Path to mario_maker binary (or set MM_BINARY; default <repo>/build/mario_maker)")
    ap.add_argument("--out", default=None, help="Directory for screenshots and game log (default: base-dir)")
    ap.add_argument("--display", default=None, help="X display like :98 (reuse if already live; default: auto-pick a free private display)")
    ap.add_argument("--actions", default=None, help="Custom action script (see run_actions)")
    ap.add_argument("--base-dir", default=None, help="Root for per-session workdirs and Xvfb logs (or set MM_BASE_DIR; default /tmp/mario-maker-play)")
    ap.add_argument("--tool-root", default=None, help="Directory containing usr/bin and usr/lib for Xvfb/xdotool (or set MM_TOOL_ROOT)")
    args = ap.parse_args()

    try:
        with GameSession(args.map, args.out, args.binary, args.display,
                         base_dir=args.base_dir, tool_root=args.tool_root) as s:
            if args.actions:
                s.run_actions(args.actions)
            else:
                # Default smoke sequence: menu -> Play Game -> walk right -> jump -> screenshots.
                s.shot("01-menu.png")
                s.press("Return", 150)
                s.wait(2.5)
                s.shot("02-spawn.png")
                s.keydown("Right")
                s.wait(0.6)
                s.keyup("Right")
                s.wait(0.2)
                s.shot("03-right.png")
                s.keydown("Up")
                s.wait(0.22)
                s.shot("04-jump.png")
                s.keyup("Up")
                s.wait(0.9)
                s.shot("05-landed.png")
            # Release any keys that were left held by custom 'down' actions before ESC.
            if s.proc is not None and s.proc.poll() is None:
                for k in ("Right", "Left", "Up", "Down", "LeftShift", "z", "Return"):
                    s.keyup(k)
        print(f"Screenshots saved in {os.path.abspath(args.out or get_base_dir(args.base_dir))}")
    except (RuntimeError, OSError, ValueError, IndexError, subprocess.CalledProcessError) as exc:
        ap.error(str(exc))


if __name__ == "__main__":
    main()
