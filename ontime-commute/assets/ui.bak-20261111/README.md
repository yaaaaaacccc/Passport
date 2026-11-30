# 游戏 UI 图像资源

`road_scene.png` 是竖屏城市道路背景源图。固件运行时使用同目录的 `road_scene.rgb`：240×320、RGB565、小端字节序，大小固定为 153,600 字节；图像描述符在 `ui_art.c`，素材由 `ui_art.S` 的 `.incbin` 链接进应用。

替换背景后，在 macOS 上运行下面的命令重新生成固件素材：

```sh
swift tools/pack_road_scene.swift assets/ui/road_scene.png assets/ui/road_scene.rgb
```

生成器使用系统 CoreGraphics/ImageIO，无需安装图像处理依赖。转换会按源图比例直接缩放到 240×320；新增或更改尺寸时，须同步检查 `ui_art.c` 中的宽、高、步幅和 `data_size`。
