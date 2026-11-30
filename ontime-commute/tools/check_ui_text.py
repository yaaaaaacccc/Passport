#!/usr/bin/env python3
"""Reject firmware strings the 14px font cannot draw."""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
FONT = ROOT / "assets" / "fonts" / "font_ui_14.c"
SOURCES = list((ROOT / "main").glob("*.c")) + list((ROOT / "main").glob("*.h"))
STRING = re.compile(r'"((?:\\.|[^"\\])*)"')
UPLUS = re.compile(r"U\+([0-9A-Fa-f]{4})")


def unescape(raw: str) -> str:
    out = []
    i = 0
    while i < len(raw):
        if raw[i] == "\\" and i + 1 < len(raw):
            nxt = raw[i + 1]
            out.append({"n": "\n", "t": "\t", "r": "\r", "\\": "\\", '"': '"'}.get(nxt, nxt))
            i += 2
        else:
            out.append(raw[i])
            i += 1
    return "".join(out)


def main() -> int:
    covered = {int(m.group(1), 16) for m in UPLUS.finditer(FONT.read_text(encoding="utf-8", errors="replace"))}
    bad = 0
    for path in SOURCES:
        text = path.read_text(encoding="utf-8")
        if "示例" in text:
            print(f"{path.name}: contains the placeholder word")
            bad += 1
        for match in STRING.finditer(text):
            value = unescape(match.group(1))
            for ch in value:
                cp = ord(ch)
                if cp < 0x20 or cp == 0x7F:
                    continue
                if cp not in covered:
                    print(f"{path.name}: missing U+{cp:04X} {ch}")
                    bad += 1
    if bad:
        print(f"{bad} text problems")
        return 1
    print(f"ui text ok, font glyphs {len(covered)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
