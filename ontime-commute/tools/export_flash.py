#!/usr/bin/env python3
"""Copy app and merged images and write flash-info.txt.

The merged image is flashed at 0x0. It must not extend into cardid
(0x356000). Trailing 0xFF past the last real segment is truncated so a
full-image write cannot wipe the identity partition.
"""

import hashlib
import os
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
DIST = ROOT / "dist"
FACTORY = 0x300000
CARDID = 0x356000
APP_OFF = 0x10000

EXPECTED = [
    ("nvs", 0x9000, 0x6000),
    ("phy_init", 0xF000, 0x1000),
    ("factory", 0x10000, 0x300000),
    ("imgstore", 0x310000, 0x20000),
    ("imgframe", 0x330000, 0x26000),
    ("cardid", 0x356000, 0x4000),
    ("imguser", 0x35A000, 0x20000),
    ("audio", 0x37A000, 0x80000),
    ("imgava", 0x3FA000, 0x100000),
]


def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def check_partitions() -> None:
    rows = []
    for line in (ROOT / "partitions.csv").read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = [p.strip() for p in line.split(",")]
        name, _typ, _sub, off, size = parts[:5]
        rows.append((name, int(off, 16), int(size, 16)))
    if rows != EXPECTED:
        raise SystemExit(f"partition table mismatch:\n{rows}\nexpected\n{EXPECTED}")


def parse_flash_args(path: pathlib.Path) -> list[tuple[int, pathlib.Path]]:
    images = []
    for line in path.read_text(encoding="utf-8").splitlines():
        bits = line.split()
        if len(bits) == 2 and bits[0].startswith("0x"):
            images.append((int(bits[0], 16), BUILD / bits[1]))
    return images


def load_merged(images: list[tuple[int, pathlib.Path]]) -> bytes:
    candidates = [
        BUILD / "merged-binary.bin",
        BUILD / "ontime-commute-merged.bin",
        BUILD / "flash_image.bin",
    ]
    for cand in candidates:
        if cand.is_file():
            return cand.read_bytes()
    if not images:
        raise SystemExit("no merged image and no flash_args")
    end = max(off + img.stat().st_size for off, img in images)
    buf = bytearray(b"\xFF" * end)
    for off, img in images:
        data = img.read_bytes()
        buf[off : off + len(data)] = data
    return bytes(buf)


def trim(blob: bytes, images: list[tuple[int, pathlib.Path]]) -> bytes:
    end = 0
    for off, img in images:
        end = max(end, off + img.stat().st_size)
    if end > CARDID:
        raise SystemExit(f"image end 0x{end:x} overlaps cardid 0x{CARDID:x}")
    if len(blob) > end:
        tail = blob[end:]
        if any(b != 0xFF for b in tail):
            raise SystemExit("merged image has data past the last segment")
        blob = blob[:end]
    if len(blob) > CARDID:
        raise SystemExit("merged image reaches cardid")
    return blob


def main() -> int:
    check_partitions()
    app = BUILD / "ontime-commute.bin"
    if not app.is_file():
        raise SystemExit(f"missing {app}")
    app_size = app.stat().st_size
    if app_size > FACTORY:
        raise SystemExit("app exceeds factory")
    args = BUILD / "flash_args"
    images = parse_flash_args(args) if args.is_file() else [(APP_OFF, app)]
    merged = trim(load_merged(images), images)
    DIST.mkdir(exist_ok=True)
    app_out = DIST / "ontime-commute-app.bin"
    full_out = DIST / "ontime-commute-full.bin"
    shutil.copyfile(app, app_out)
    full_out.write_bytes(merged)
    remain = FACTORY - app_size
    lines = [
        "ontime-commute-app.bin",
        f"  offset: 0x{APP_OFF:x}",
        f"  size: {app_size}",
        f"  sha256: {sha256(app_out)}",
        f"  factory_limit: 0x{FACTORY:x}",
        f"  remaining: {remain}",
        "",
        "ontime-commute-full.bin",
        "  offset: 0x0",
        f"  size: {full_out.stat().st_size}",
        f"  sha256: {sha256(full_out)}",
        "  note: writing the full image from 0x0 rewrites the bootloader and",
        "  partition table. Bytes covering nvs (0x9000) are part of this image",
        "  and a full write clears saved Wi-Fi settings. The file stops before",
        "  cardid (0x356000), so it does not erase or program that partition.",
        "  Do not run erase-flash.",
        "",
        "segments:",
    ]
    for off, img in images:
        lines.append(f"  0x{off:x} {img.relative_to(BUILD)} {img.stat().st_size}")
    text = "\n".join(lines) + "\n"
    info = DIST / "flash-info.txt"
    info.write_text(text, encoding="utf-8")
    art = pathlib.Path("/opt/cursor/artifacts")
    if art.is_dir():
        for src in (app_out, full_out, info):
            shutil.copyfile(src, art / src.name)
    print(text)
    print(f"factory remaining {remain} bytes")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"export failed: {exc}", file=sys.stderr)
        raise
