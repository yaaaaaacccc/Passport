# 游戏 UI 图像资源

`assets/ui-src` 保存 PNG 主素材。小区、城市和公路的完整场景图只作为远景素材；打包脚本会自动从每张 240×320 主图保留顶部 240×44 天际线，并补上无道路的 40 像素地平线色带，生成 240×84 的 `road_backdrop_*.png` 和 RGB565 固件资源。道路、车道线、弯道和路边设施由 `main/ride_view.c` 动态绘制，避免背景图里的静态道路与运行时路面重叠。

重新打包全部素材：

```sh
python3 tools/pack_ui_art_png.py --src assets/ui-src --out assets/ui
```

三个远景图合计 120,960 字节，原来的三张全屏图合计 460,800 字节。打包器同时更新 `ui_art.c`、`ui_art.h` 和 `ui_art.S` 中的图像尺寸、数据长度及链接资源。
