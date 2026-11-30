#!/usr/bin/env python3
"""把 Noto Serif SC（Noto Serif CJK 简体子集）光栅成界面用的衬线点阵。

数字和汉字来自同一套衬线，不再使用无衬线黑体。
"""

import hashlib
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.environ.get("YZX_FONT_SERIF", "/tmp/yzx-font/NotoSerifSC-Regular.otf")
OUT_C = os.path.join(ROOT, "src", "yzx_font_data.c")
OUT_MD = os.path.join(ROOT, "assets", "FONT_SOURCES.md")
CHARS = "一炷香已尽确认再燃向点改时下长按熄灭续分设钟暂停·−+0123456789: "


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def raster(font, ch):
    if ch == " ":
        adv = max(3, int(round(font.getlength(ch))))
        return {"cp": 32, "w": 1, "h": 1, "adv": adv, "xoff": 0, "yoff": 0, "nibs": [0]}
    canvas = Image.new("L", (160, 160), 0)
    draw = ImageDraw.Draw(canvas)
    origin = 40
    draw.text((origin, origin), ch, font=font, fill=255, anchor="ls")
    bbox = canvas.getbbox()
    if not bbox:
        raise SystemExit("缺字 %r U+%04X" % (ch, ord(ch)))
    crop = canvas.crop(bbox)
    w, h = crop.size
    adv = max(w + max(0, bbox[0] - origin), int(round(font.getlength(ch))))
    yoff = bbox[1] - origin
    xoff = bbox[0] - origin
    nibs = []
    px = crop.load()
    for y in range(h):
        for x in range(0, w, 2):
            left = (px[x, y] * 15 + 127) // 255
            right = (px[x + 1, y] * 15 + 127) // 255 if x + 1 < w else 0
            nibs.append((left << 4) | right)
    return {
        "cp": ord(ch),
        "w": w,
        "h": h,
        "adv": adv,
        "xoff": xoff,
        "yoff": yoff,
        "nibs": nibs,
    }


def emit_font(name, glyphs, line_h, bits, lines):
    for g in glyphs:
        g["ofs"] = len(bits)
        bits.extend(g["nibs"])
    lines.append("static const yzx_glyph_t %s_glyphs[] = {" % name)
    for g in glyphs:
        lines.append(
            "    {0x%04Xu, %d, %d, %d, %d, %d, %du},"
            % (g["cp"], g["w"], g["h"], g["adv"], g["xoff"], g["yoff"], g["ofs"])
        )
    lines.append("};")


def main():
    if not os.path.isfile(FONT):
        raise SystemExit("找不到衬线字体: %s" % FONT)
    os.makedirs(os.path.join(ROOT, "assets"), exist_ok=True)
    bits = []
    lines = ['#include "yzx_font.h"', "", "/* tools/gen_font.py 生成，衬线，含数字。 */"]
    fonts = [("yzx_body", 14), ("yzx_title", 16), ("yzx_duration", 20)]
    counts = {}
    for name, size in fonts:
        face = ImageFont.truetype(FONT, size)
        glyphs = [raster(face, ch) for ch in CHARS]
        emit_font(name, glyphs, size, bits, lines)
        counts[name] = len(glyphs)
    lines.append("static const uint8_t yzx_bits[] = {")
    for i in range(0, len(bits), 16):
        lines.append("    " + ", ".join("%3d" % b for b in bits[i : i + 16]) + ",")
    lines.append("};")
    lines.append("const yzx_font_t yzx_font_body = {yzx_body_glyphs, yzx_bits, %d, 14};" % counts["yzx_body"])
    lines.append("const yzx_font_t yzx_font_title = {yzx_title_glyphs, yzx_bits, %d, 16};" % counts["yzx_title"])
    lines.append("const yzx_font_t yzx_font_duration = {yzx_duration_glyphs, yzx_bits, %d, 20};" % counts["yzx_duration"])
    lines.append("const yzx_font_t yzx_font_time = {yzx_body_glyphs, yzx_bits, %d, 14};" % counts["yzx_body"])
    lines.append("")
    with open(OUT_C, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    digest = sha256(FONT)
    md = """# 字体子集

界面汉字和数字都来自同一套衬线：

- 文件：Noto Serif SC Regular（Noto Serif CJK 简体子集，不是 Noto Sans）
- 版本：noto-cjk Serif 2.003，`Serif/SubsetOTF/SC/NotoSerifSC-Regular.otf`
- 地址：<https://github.com/notofonts/noto-cjk/blob/Serif2.003/Serif/SubsetOTF/SC/NotoSerifSC-Regular.otf>
- sha256：`%s`
- 许可：SIL Open Font License 1.1，见 `assets/licenses/OFL-1.1.txt`

固件只嵌入 `src/yzx_font_data.c` 里的 14 / 16 / 20 px 点阵。字库原件不进仓库。

```bash
YZX_FONT_SERIF=/path/to/NotoSerifSC-Regular.otf python3 tools/gen_font.py
```
""" % digest
    with open(OUT_MD, "w", encoding="utf-8") as f:
        f.write(md)
    print("glyphs", sum(counts.values()), "bytes", len(bits), "sha", digest)


if __name__ == "__main__":
    sys.exit(main() or 0)
