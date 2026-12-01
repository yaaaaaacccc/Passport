# 美味时间（FoloToy AI Passport 烹饪计时器）

运行在 **FoloToy AI Passport（ESP32-C3，240×320 ST7789P3 竖屏，R30 圆角裁切，三键无触控）** 上的嵌入式烹饪计时器固件，UI 布局、RGB565 色彩体系、动效节奏与三键交互逻辑完全按照设计稿 `ai_passport_ui.html` 实现。

## 六大核心页面与交互

| 页面 | 视觉与动效 | 三键操作（UP / DOWN / OK） |
| --- | --- | --- |
| **01 待机预设页** | 顶栏 CW2017 实时电量 + `1/5` + 喇叭图标；珐琅锅内嵌 `06:00` 等宽大数字 + 蓝火苗呼吸；底部菜品胶囊（溏心蛋/泡面/饺子/炖汤/自定义）+ 5 指示点 | `UP/DOWN` 切换预设；`OK` 短按点火（选自定义时进 02）；`OK` 长按 1s 进 02 |
| **02 自定义调时页** | 顶栏「自定义时间」+ `1/2 分` / `2/2 秒` 徽章；背景锅体淡化至 34%，居中卡片高亮编辑分/秒位 | `UP/DOWN` 短按/长按连发 ±1；`OK` 短按切秒位/确认点火；`OK` 长按返回 01 |
| **03 烹饪中（正常）** | 顶栏橙色菜品徽章；双层橙黄火焰摇曳 + 底部暖光晕 + 柔和上升蒸汽 + 锅盖间歇微颤 + 进度条 | `UP` +1 分；`DOWN` -1 分（保底 10s）；`OK` 短按暂停进 05；`OK` 长按重置 |
| **04 临近出锅（<10% 或 ≤15s）** | 顶栏脉冲「即将出锅」；高频旺盛火焰 + 锅盖高频颤动 + 漫画震动弧线 `(( ))` + 琥珀黄倒计时 | `UP` +1 分（可退回 03）；`DOWN` 禁用防误触；`OK` 短按暂停；`OK` 长按重置 |
| **05 暂停保温态** | 顶栏「⏸ 已暂停」；收缩为蓝-琥珀保温火苗；数字柔和闪烁 +「小火保温」副标签 | `UP/DOWN` 禁用；`OK` 短按恢复大火；`OK` 长按熄火重置 |
| **06 到点响铃** | 顶栏脉冲「时间到!」；熄火红色警示光环 + 整锅高频晃动 + 锅盖弹跳 + 爆发蒸汽云 + ES8311 双响铃声循环 | **任意键** 关火停铃 → 播放「掀盖散香」收尾动效并返回 01 |

## 本地测试与 6 屏 UI 预览

核心逻辑与 240×320 RGB565 渲染器为同一套纯 C 代码，可在 macOS/Linux 主机直接运行单元测试和导出 6 屏预览图：

```bash
make test
make preview
```

输出文件：`preview-frames/01_idle.png` ~ `06_finished.png` 与合成总览 `preview-frames/all_6_screens.png`。

## 交叉编译（ESP-IDF v5.5.3）

```bash
chmod +x tools/build_firmware.sh
./tools/build_firmware.sh
```

编译产物位于 `dist/meiwei-shijian-app.bin`（信息与 SHA-256 见 `dist/flash-info.txt`），分区表严格沿用 FoloToy AI Passport 原厂 8MB 布局（`factory` 偏移 `0x10000`，大小 `0x300000`），不触碰 `nvs` 与 `cardid`。

## 安全烧录（仅写 App 分区）

**切勿执行 `erase-flash`**，仅将应用镜像写入 `0x10000`：

```bash
esptool.py --chip esp32c3 -p /dev/cu.usbmodem101 -b 460800 \
  write_flash 0x10000 dist/meiwei-shijian-app.bin
```
