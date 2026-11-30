#!/usr/bin/env python3
"""把同源渲染器写出的 PPM 收成 PNG / GIF。像素不在这里重画。"""

import glob
import os
import sys

from PIL import Image

def ppm_to_png(src, dst):
    im = Image.open(src).convert("RGB")
    im.save(dst, "PNG")
    print(dst, im.size)


def frames_to_gif(directory, dst, duration_ms):
    paths = sorted(glob.glob(os.path.join(directory, "frame_*.ppm")))
    if not paths:
        raise SystemExit("没有帧: " + directory)
    frames = [Image.open(p).convert("P", palette=Image.ADAPTIVE, colors=32) for p in paths]
    frames[0].save(
        dst,
        save_all=True,
        append_images=frames[1:],
        duration=duration_ms,
        loop=0,
        optimize=False,
        disposal=2,
    )
    print(dst, len(frames), "frames", duration_ms, "ms")


def main():
    if len(sys.argv) < 2:
        raise SystemExit("用法: pack_images.py png <in.ppm> <out.png> | gif <dir> <out.gif> <frame_ms>")
    if sys.argv[1] == "png":
        ppm_to_png(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == "gif":
        frames_to_gif(sys.argv[2], sys.argv[3], int(sys.argv[4]))
    else:
        raise SystemExit("未知命令")


if __name__ == "__main__":
    main()
