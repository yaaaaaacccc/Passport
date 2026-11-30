#!/bin/sh
# Rebuild assets/fonts/font_ui_14.c. Needs DejaVuSans.ttf, NotoSansSC-Regular.otf
# and lv_font_conv 1.5.3. The committed C file is what the firmware builds.
set -eu
DEJAVU=${DEJAVU:-/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf}
NOTO=${NOTO:-/tmp/fonts/NotoSansSC-Regular.otf}
CONV=${CONV:-/tmp/lvfont/package/lv_font_conv.js}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
python3 - << 'PY'
chars = []
for row in range(16, 56):
    col_max = 94 if row < 55 else 89
    for col in range(1, col_max + 1):
        chars.append(bytes([0xA0 + row, 0xA0 + col]).decode("gb2312"))
assert len(chars) == 3755
open("/tmp/fonts/cjk_symbols.txt", "w", encoding="utf-8").write("".join(chars) + "：，。·（）★")
PY
node "$CONV" \
  --font "$DEJAVU" --range 0x20-0x7E --symbols '·' \
  --font "$NOTO" --symbols "$(cat /tmp/fonts/cjk_symbols.txt)" \
  --size 14 --bpp 1 --no-compress --no-kerning \
  --format lvgl --lv-font-name font_ui_14 --lv-include lvgl.h \
  -o "$ROOT/assets/fonts/font_ui_14.c"
