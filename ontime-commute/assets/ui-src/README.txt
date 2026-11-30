游戏 UI 的 PNG 主素材（小区/城市/公路完整场景 + 车辆等精灵）。
打包器会从三个完整场景图自动生成 240×84 的 road_backdrop_* 远景图，
动态道路由固件绘制，避免把静态路面再次叠到滚动道路下方。
重新打包到 assets/ui：
  python3 tools/pack_ui_art_png.py --src assets/ui-src --out assets/ui
