#!/usr/bin/env python3
"""Convert host preview PPMs to PNGs and compose a 3x2 sheet with R30 rounded corners."""

import os
import sys
from PIL import Image, ImageDraw

SCREENS = [
    "01_idle",
    "02_custom",
    "03_running",
    "04_warning",
    "05_paused",
    "06_finished",
]


def round_mask(w, h, r):
    mask = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle((0, 0, w - 1, h - 1), radius=r, fill=255)
    return mask


def main():
    d = sys.argv[1] if len(sys.argv) > 1 else "preview-frames"
    imgs = []
    for name in SCREENS:
        ppm = os.path.join(d, f"{name}.ppm")
        png = os.path.join(d, f"{name}.png")
        im = Image.open(ppm).convert("RGB")
        im.save(png)
        imgs.append(im)

    # 3x2 contact sheet with R30 bezel preview
    pad = 24
    w, h = 240, 320
    sheet = Image.new("RGB", (w * 3 + pad * 4, h * 2 + pad * 3), (14, 16, 21))
    mask = round_mask(w, h, 30)
    for idx, im in enumerate(imgs):
        col = idx % 3
        row = idx // 3
        x = pad + col * (w + pad)
        y = pad + row * (h + pad)
        sheet.paste(im, (x, y), mask)

    out_sheet = os.path.join(d, "all_6_screens.png")
    sheet.save(out_sheet)
    print(f"Saved 6 PNGs + {out_sheet}")


if __name__ == "__main__":
    main()
