#!/usr/bin/env python3
"""Pack transparent PNG masters into LVGL RGB565 / RGB565A8 firmware blobs.

Unlike the original packer, this reads real PNG alpha. It never chroma-keys
magenta. Drop the target-size PNGs into a folder (default: assets/png next to
this script) and run:

    python3 pack_ui_art.py
    python3 pack_ui_art.py --src assets/png --out assets/ui

The generated ui_art.c / ui_art.h / ui_art.S are suggestions for the firmware
tree. This tool does not write to any machine other than the current workspace.
"""

from __future__ import annotations

import argparse
import pathlib
from typing import List, Tuple

import numpy as np
from PIL import Image, ImageDraw

# (symbol, filename, width, height, has_alpha)
ASSETS: List[Tuple[str, str, int, int, bool]] = [
    ("art_menu", "menu.png", 240, 320, False),
    ("art_car", "art_car.png", 108, 108, True),
    ("art_bike", "art_bike.png", 74, 108, True),
    ("art_walk", "art_walk.png", 108, 108, True),
    ("art_car_sm", "art_car_sm.png", 58, 58, True),
    ("art_bike_sm", "art_bike_sm.png", 39, 58, True),
    ("art_walk_sm", "art_walk_sm.png", 64, 64, True),
    ("art_token", "art_token.png", 40, 40, True),
    ("art_light", "art_light.png", 118, 118, True),
    ("art_road_scene_home", "road_backdrop_home.png", 240, 84, False),
    ("art_road_scene_city", "road_backdrop_city.png", 240, 84, False),
    ("art_road_scene_highway", "road_backdrop_highway.png", 240, 84, False),
    ("art_cheer", "art_cheer.png", 61, 96, True),
    ("art_ride_car", "ride_player_car_rear.png", 64, 64, True),
    ("art_ride_bike", "ride_player_ebike_rear.png", 48, 72, True),
    ("art_ride_walk", "ride_player_walk_rear.png", 40, 64, True),
    ("art_ride_oncoming", "ride_oncoming_car.png", 64, 64, True),
    ("art_ride_cone", "ride_cone.png", 32, 40, True),
    ("art_ride_barrier", "ride_barrier.png", 64, 32, True),
    ("art_ride_pothole", "ride_pothole.png", 48, 24, True),
    ("art_ride_light", "ride_light_sm.png", 28, 48, True),
    ("art_ride_tree", "ride_tree.png", 48, 72, True),
    ("art_ride_side_person", "ride_side_person.png", 32, 56, True),
    ("art_ride_cross_person", "ride_cross_person.png", 40, 56, True),
]



def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def pack_rgb565(im: Image.Image) -> bytes:
    arr = np.array(im.convert("RGB"), dtype=np.uint16)
    c = ((arr[:, :, 0] & 0xF8) << 8) | ((arr[:, :, 1] & 0xFC) << 3) | (arr[:, :, 2] >> 3)
    return c.astype("<u2").tobytes()


def pack_rgb565a8(im: Image.Image) -> bytes:
    arr = np.array(im.convert("RGBA"))
    rgb = arr[:, :, :3].astype(np.uint16)
    a = arr[:, :, 3]
    # Fully transparent pixels are written as black + 0 to avoid fringe
    # if a consumer ignores alpha. Color is otherwise straight (not premultiplied).
    rgb[a == 0] = 0
    c = ((rgb[:, :, 0] & 0xF8) << 8) | ((rgb[:, :, 1] & 0xFC) << 3) | (rgb[:, :, 2] >> 3)
    return c.astype("<u2").tobytes() + a.tobytes()


def load_exact(path: pathlib.Path, w: int, h: int) -> Image.Image:
    if not path.is_file():
        raise FileNotFoundError(f"missing PNG: {path}")
    im = Image.open(path)
    if im.size != (w, h):
        im = im.resize((w, h), Image.Resampling.LANCZOS)
        print(f"  warning: {path.name} resized to {w}x{h}")
    return im


def build_scene_backdrops(src: pathlib.Path) -> None:
    """Keep only the far skyline; the road surface is rendered in firmware."""
    bands = {
        "home": ((126, 153, 112), (106, 140, 80)),
        "city": ((126, 151, 158), (137, 154, 151)),
        "highway": ((126, 160, 105), (92, 148, 72)),
    }
    for biome in ("home", "city", "highway"):
        scene = load_exact(src / f"road_scene_{biome}.png", 240, 320).convert("RGB")
        backdrop = Image.new("RGB", (240, 84))
        backdrop.paste(scene.crop((0, 0, 240, 44)), (0, 0))
        draw = ImageDraw.Draw(backdrop)
        top, bottom = bands[biome]
        for y in range(44, 84):
            t = (y - 44) / 40
            color = tuple(round(a + (b - a) * t) for a, b in zip(top, bottom))
            draw.line((0, y, 239, y), fill=color)
        backdrop.save(src / f"road_backdrop_{biome}.png", optimize=True)


def write_sources(out: pathlib.Path, blobs: list) -> None:
    asm = [".section .rodata", ".align 4"]
    for name, fn, _w, _h, n, _alpha in blobs:
        asm.append(f".global {name}_map")
        asm.append(f"{name}_map:")
        asm.append(f'.incbin "{fn}"')
    (out / "ui_art.S").write_text("\n".join(asm) + "\n", encoding="utf-8")

    lines = ['#include "ui_art.h"', ""]
    for name, fn, w, h, n, alpha in blobs:
        cf = "LV_COLOR_FORMAT_RGB565A8" if alpha else "LV_COLOR_FORMAT_RGB565"
        lines.append(f"extern const uint8_t {name}_map[];")
        lines.append(f"const lv_image_dsc_t {name} = {{")
        lines.append("    .header.magic = LV_IMAGE_HEADER_MAGIC,")
        lines.append(f"    .header.cf = {cf},")
        lines.append("    .header.flags = 0,")
        lines.append(f"    .header.w = {w},")
        lines.append(f"    .header.h = {h},")
        lines.append(f"    .header.stride = {w * 2},")
        lines.append(f"    .data_size = {n},")
        lines.append(f"    .data = {name}_map,")
        lines.append("};")
        lines.append("")
    (out / "ui_art.c").write_text("\n".join(lines), encoding="utf-8")
    (out / "ui_art.h").write_text(
        "#pragma once\n#include \"lvgl.h\"\n\n"
        + "\n".join(f"extern const lv_image_dsc_t {name};" for name, *_ in blobs)
        + "\n",
        encoding="utf-8",
    )


def main() -> None:
    here = pathlib.Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--src", type=pathlib.Path, default=here / "assets" / "png",
                    help="folder of target-size PNG files")
    ap.add_argument("--out", type=pathlib.Path, default=here / "assets" / "ui",
                    help="output folder for .rgb and ui_art.*")
    args = ap.parse_args()
    src = args.src
    out = args.out
    out.mkdir(parents=True, exist_ok=True)
    build_scene_backdrops(src)

    blobs = []
    total = 0
    for name, fn, w, h, alpha in ASSETS:
        im = load_exact(src / fn, w, h)
        stem = fn.replace(".png", ".rgb")
        if alpha:
            raw = pack_rgb565a8(im)
        else:
            raw = pack_rgb565(im)
        (out / stem).write_bytes(raw)
        blobs.append((name, stem, w, h, len(raw), alpha))
        total += len(raw)
        kind = "RGB565A8" if alpha else "RGB565"
        print(f"{name:16s} {w}x{h:<4d} {kind:10s} {len(raw):7d}  {stem}")

    write_sources(out, blobs)
    print(f"total bytes {total}")
    print(f"wrote {out / 'ui_art.c'}, {out / 'ui_art.h'}, {out / 'ui_art.S'}")


if __name__ == "__main__":
    main()
