#!/usr/bin/env python3
"""Print how much of the 3MB factory partition the app image still has free."""

import os
import sys

FACTORY = 0x300000


def main() -> int:
    path = sys.argv[1] if len(sys.argv) > 1 else "build/ontime-commute.bin"
    if not os.path.isfile(path):
        print(f"factory fit: {path} not ready")
        return 0
    size = os.path.getsize(path)
    remain = FACTORY - size
    print(
        f"APP {os.path.basename(path)} size={size} bytes "
        f"({size / 1024:.1f} KiB) factory=0x300000 "
        f"remain={remain} bytes ({remain / 1024:.1f} KiB)"
    )
    if size > FACTORY or size <= 0:
        print("ERROR: app does not fit in factory 0x300000")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
