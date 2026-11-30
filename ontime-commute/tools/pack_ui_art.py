#!/usr/bin/env python3
"""Crop Q-style art and emit RGB565 / RGB565A8 blobs plus an assembly incbin."""

import pathlib
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC = pathlib.Path("/opt/cursor/artifacts/assets")
OUT = ROOT / "assets" / "ui"
OUT.mkdir(parents=True, exist_ok=True)


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def chroma_alpha(r, g, b):
    # Magenta backdrop. Low green and high red/blue means background.
    if r > 170 and b > 170 and g < 140 and (r + b) > g * 3:
        # 0 at pure magenta, rising as green appears or red/blue drop.
        mag = ((r - 255) ** 2 + g ** 2 + (b - 255) ** 2) ** 0.5
        if mag < 70:
            return 0
        if mag < 130:
            return int((mag - 70) * 255 / 60)
    return 255


def crop_key(im):
    im = im.convert("RGB")
    w, h = im.size
    px = im.load()
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            if chroma_alpha(*px[x, y]) > 20:
                if x < minx:
                    minx = x
                if y < miny:
                    miny = y
                if x > maxx:
                    maxx = x
                if y > maxy:
                    maxy = y
    pad = 4
    minx = max(0, minx - pad)
    miny = max(0, miny - pad)
    maxx = min(w - 1, maxx + pad)
    maxy = min(h - 1, maxy + pad)
    return im.crop((minx, miny, maxx + 1, maxy + 1))


def fit_h(im, height):
    w, h = im.size
    nw = max(1, int(w * height / h))
    return im.resize((nw, height), Image.Resampling.LANCZOS)


def pack_rgb(im, path):
    im = im.convert("RGB")
    w, h = im.size
    raw = bytearray()
    for r, g, b in im.getdata():
        c = rgb565(r, g, b)
        raw.append(c & 0xFF)
        raw.append(c >> 8)
    path.write_bytes(raw)
    return w, h, len(raw)


def pack_a8(im, path):
    im = im.convert("RGB")
    w, h = im.size
    color = bytearray()
    alpha = bytearray()
    for r, g, b in im.getdata():
        a = chroma_alpha(r, g, b)
        c = rgb565(r, g, b)
        color.append(c & 0xFF)
        color.append(c >> 8)
        alpha.append(a)
    path.write_bytes(color + alpha)
    return w, h, len(color) + len(alpha)


def main():
    blobs = []
    menu = Image.open(SRC / "menu_scene.jpg").convert("RGB")
    menu = menu.resize((240, 320), Image.Resampling.LANCZOS)
    w, h, n = pack_rgb(menu, OUT / "menu.rgb")
    blobs.append(("art_menu", "menu.rgb", w, h, n, False))

    sprites = {
        "art_car": ("veh_car.jpg", 108),
        "art_bike": ("veh_bike.jpg", 108),
        "art_walk": ("veh_walk.jpg", 108),
        "art_car_sm": ("veh_car.jpg", 58),
        "art_bike_sm": ("veh_bike.jpg", 58),
        "art_walk_sm": ("veh_walk.jpg", 64),
        "art_token": ("veh_walk.jpg", 40),
        "art_light": ("traffic_light.jpg", 118),
        "art_cheer": ("boy_cheer.jpg", 96),
    }
    for name, (src, height) in sprites.items():
        im = fit_h(crop_key(Image.open(SRC / src)), height)
        w, h, n = pack_a8(im, OUT / f"{name}.rgb")
        blobs.append((name, f"{name}.rgb", w, h, n, True))
        print(f"{name} {w}x{h} {n}")

    asm = [
        ".section .rodata",
        ".align 4",
    ]
    for name, fn, w, h, n, alpha in blobs:
        asm.append(f".global {name}_map")
        asm.append(f"{name}_map:")
        asm.append(f'.incbin "{fn}"')
    (OUT / "ui_art.S").write_text("\n".join(asm) + "\n", encoding="utf-8")

    lines = [
        '#include "ui_art.h"',
        "",
    ]
    for name, fn, w, h, n, alpha in blobs:
        cf = "LV_COLOR_FORMAT_RGB565A8" if alpha else "LV_COLOR_FORMAT_RGB565"
        flags = "0"
        stride = w * 2
        lines.append(f"extern const uint8_t {name}_map[];")
        lines.append(f"const lv_image_dsc_t {name} = {{")
        lines.append("    .header.magic = LV_IMAGE_HEADER_MAGIC,")
        lines.append(f"    .header.cf = {cf},")
        lines.append(f"    .header.flags = {flags},")
        lines.append(f"    .header.w = {w},")
        lines.append(f"    .header.h = {h},")
        lines.append(f"    .header.stride = {stride},")
        lines.append(f"    .data_size = {n},")
        lines.append(f"    .data = {name}_map,")
        lines.append("};")
        lines.append("")
    (OUT / "ui_art.c").write_text("\n".join(lines), encoding="utf-8")
    (OUT / "ui_art.h").write_text(
        "#pragma once\n#include \"lvgl.h\"\n\n"
        + "\n".join(f"extern const lv_image_dsc_t {name};" for name, *_ in blobs)
        + "\n",
        encoding="utf-8",
    )
    total = sum(n for *_, n, _a in blobs)
    print("total bytes", total)


if __name__ == "__main__":
    main()
