#!/usr/bin/env python3
"""把无字源图缩到 240×320，并生成 Flash 用的 RGB565。

待燃/设时底板里的满长香会被邻域填掉，避免和运行时画的香叠成两根。
已尽图保留 v4 的灰堆和短香头，不再另画。
"""

import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "assets", "sources")
OUT_DIR = os.path.join(ROOT, "src")
W, H = 240, 320


def pack565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def stickish(p):
    r, g, b = p
    return 100 < r < 210 and r > b + 18 and g > b and g < 190 and (r - g) < 70


def erase_stick(im):
    """在缩放前清掉满长香。缩图会把细香晕成一条淡线，所以必须在原分辨率上做。"""
    px = im.load()
    w, h = im.size
    scale = h / 320.0
    cx = w // 2
    y0 = int(90 * scale)
    y1 = int(242 * scale)
    mask = [[False] * w for _ in range(h)]
    for y in range(y0, y1):
        for x in range(cx - 14, cx + 15):
            if 0 <= x < w and stickish(px[x, y]):
                mask[y][x] = True
    # 抗锯齿边缘比香身更淡，沿已识别的香再扩两像素。
    extra = []
    for y in range(h):
        for x in range(w):
            if not mask[y][x]:
                continue
            for dy in (-2, -1, 0, 1, 2):
                for dx in (-2, -1, 0, 1, 2):
                    yy, xx = y + dy, x + dx
                    if 0 <= yy < h and 0 <= xx < w and not mask[yy][xx]:
                        extra.append((yy, xx))
    for y, x in extra:
        if y0 <= y < y1:
            mask[y][x] = True
    for y in range(h):
        xs = [x for x in range(w) if mask[y][x]]
        if not xs:
            continue
        left = xs[0] - 1
        while left >= 0 and mask[y][left]:
            left -= 1
        right = xs[-1] + 1
        while right < w and mask[y][right]:
            right += 1
        if left < 0 or right >= w:
            continue
        lc = px[left, y]
        rc = px[right, y]
        span = max(1, right - left)
        for x in xs:
            t = (x - left) / span
            px[x, y] = tuple(int(lc[i] * (1 - t) + rc[i] * t + 0.5) for i in range(3))
    return im


def to_array(im):
    px = im.load()
    out = []
    for y in range(H):
        for x in range(W):
            out.append(pack565(*px[x, y]))
    return out


def emit(name, values, path):
    lines = [
        '#include <stdint.h>',
        '#include "yzx_config.h"',
        "",
        "/* 由 tools/convert_assets.py 从 assets/sources 生成。不要手改。 */",
        "const uint16_t %s[YZX_SCREEN_W * YZX_SCREEN_H] = {" % name,
    ]
    for i in range(0, len(values), 12):
        chunk = ", ".join("0x%04x" % v for v in values[i : i + 12])
        lines.append("    " + chunk + ",")
    lines.append("};")
    lines.append("")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(path, len(values), "pixels")


def main():
    idle_src = Image.open(os.path.join(SRC, "idle-set-base-source.png")).convert("RGB")
    burned_src = Image.open(os.path.join(SRC, "burned-out-v4-source.png")).convert("RGB")
    idle = erase_stick(idle_src).resize((W, H), Image.Resampling.LANCZOS)
    burned = burned_src.resize((W, H), Image.Resampling.LANCZOS)
    preview = os.path.join(ROOT, "assets", "sources")
    idle.save(os.path.join(preview, "desk-240.png"))
    burned.save(os.path.join(preview, "burned-240.png"))
    emit("yzx_bg_desk", to_array(idle), os.path.join(OUT_DIR, "yzx_bg_desk.c"))
    emit("yzx_bg_burned", to_array(burned), os.path.join(OUT_DIR, "yzx_bg_burned.c"))


if __name__ == "__main__":
    sys.exit(main() or 0)
