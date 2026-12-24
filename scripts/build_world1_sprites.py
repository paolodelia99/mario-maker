#!/usr/bin/env python3
"""Build the transparent extras sprite atlas (castle + lifts) for World 1.

Extracts raw pixels from the tracked reference stage PNGs using ImageMagick
(raw RGBA in/out) and writes a deterministic 160x128 RGBA PNG.
"""
from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REF_DIR = ROOT / "assets" / "imgs"
REF_1_1 = REF_DIR / "NES - Super Mario Bros. - Stages - World 1-1.png"
REF_1_2 = REF_DIR / "NES - Super Mario Bros. - Stages - World 1-2.png"
REF_1_3 = REF_DIR / "NES - Super Mario Bros. - Stages - World 1-3.png"
OUT_PATH = ROOT / "assets" / "tilesets" / "world1-objects.png"

W, H = 160, 128
SKY = (0x5C, 0x94, 0xFC)
BLACK = (0x00, 0x00, 0x00)


def image_tool() -> str:
    magick = shutil.which("magick")
    if magick:
        return magick
    convert = shutil.which("convert")
    if convert:
        return convert
    raise SystemExit("build_world1_sprites: ImageMagick (magick or convert) not found")


def read_rgba(tool: str, path: Path, x: int, y: int, w: int, h: int) -> bytes:
    if not path.is_file():
        raise SystemExit(f"build_world1_sprites: missing reference image: {path}")
    result = subprocess.run(
        [tool, str(path), "-crop", f"{w}x{h}+{x}+{y}", "+repage", "-depth", "8", "rgba:-"],
        check=True,
        stdout=subprocess.PIPE,
    )
    data = result.stdout
    expected = w * h * 4
    if len(data) != expected:
        raise SystemExit(
            f"build_world1_sprites: crop {path.name} ({x},{y},{w},{h}) returned "
            f"{len(data)} bytes, expected {expected}"
        )
    return data


def key_to_transparent(data: bytes, w: int, h: int, key: tuple[int, int, int]) -> bytearray:
    out = bytearray(data)
    kr, kg, kb = key
    for i in range(0, w * h * 4, 4):
        if out[i] == kr and out[i + 1] == kg and out[i + 2] == kb:
            out[i + 3] = 0
    return out


def opaque_pixels(data: bytes) -> int:
    return sum(1 for i in range(3, len(data), 4) if data[i] != 0)


def paste(canvas: bytearray, sprite: bytes, dst_x: int, dst_y: int, w: int, h: int) -> None:
    for row in range(h):
        src_start = row * w * 4
        dst_start = ((dst_y + row) * W + dst_x) * 4
        canvas[dst_start:dst_start + w * 4] = sprite[src_start:src_start + w * 4]


def build_canvas(tool: str) -> bytearray:
    canvas = bytearray(W * H * 4)

    castle = key_to_transparent(read_rgba(tool, REF_1_1, 3232, 128, 80, 80), 80, 80, SKY)
    lift3 = key_to_transparent(read_rgba(tool, REF_1_3, 880, 97, 48, 8), 48, 8, SKY)
    lift4 = key_to_transparent(read_rgba(tool, REF_1_2, 2224, 353, 64, 8), 64, 8, BLACK)

    checks = [
        ("castle", castle, 2000),
        ("lift3", lift3, 150),
        ("lift4", lift4, 150),
    ]
    for name, sprite, minimum in checks:
        opaque = opaque_pixels(sprite)
        if opaque <= minimum:
            raise SystemExit(
                f"build_world1_sprites: {name} has only {opaque} opaque pixels (expected > {minimum}); "
                "crop offsets are likely wrong"
            )

    paste(canvas, castle, 0, 0, 80, 80)
    paste(canvas, lift3, 0, 80, 48, 8)
    paste(canvas, lift4, 0, 96, 64, 8)
    return canvas


def encode_png(tool: str, canvas: bytes) -> bytes:
    # Exclude timestamp chunks so repeated runs are byte-identical.
    result = subprocess.run(
        [
            tool,
            "-size", f"{W}x{H}",
            "-depth", "8",
            "rgba:-",
            "-define", "png:exclude-chunks=date,time",
            "-define", "png:color-type=6",
            "png:-",
        ],
        input=bytes(canvas),
        check=True,
        stdout=subprocess.PIPE,
    )
    return result.stdout


def main(argv: list[str]) -> int:
    check = "--check" in argv[1:]
    tool = image_tool()
    png = encode_png(tool, build_canvas(tool))

    if check:
        if not OUT_PATH.is_file():
            print(f"build_world1_sprites: missing output: {OUT_PATH}", file=sys.stderr)
            return 1
        if OUT_PATH.read_bytes() != png:
            print(
                f"build_world1_sprites: stale output: {OUT_PATH}; "
                "run python3 scripts/build_world1_sprites.py",
                file=sys.stderr,
            )
            return 1
        print(f"build_world1_sprites: up to date: {OUT_PATH}")
        return 0

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    tmp_path = OUT_PATH.with_name(OUT_PATH.name + ".tmp")
    tmp_path.write_bytes(png)
    tmp_path.replace(OUT_PATH)
    print(f"build_world1_sprites: wrote {OUT_PATH} ({len(png)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
