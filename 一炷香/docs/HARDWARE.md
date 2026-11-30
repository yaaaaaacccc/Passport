# 板级配置来源

目标板是 FoloToy AI Passport，ESP32-C3，8 MB flash，无 PSRAM，240×320 ST7789P3 竖屏，UP / DOWN / OK 三键。音频 ES8311 和被动 NFC 不在本期。

公开资料（2026-11-18 读取）：

| 内容 | 地址 |
| --- | --- |
| 仓库 `main` | <https://github.com/FoloToy/ai-passport/commit/e85197d56abe92c35a1cfb84fad85fba2545c9cc> |
| 引脚 | <https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/components/bsp/include/bsp_pins.h> |
| 屏幕初始化 | <https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/components/bsp/src/bsp_display.c> |
| 中文硬件指南 | <https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.zh_CN.md> |
| 产品规格 | <https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/docs/hardware-design/specifications.md> |
| 演示分区表 | <https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/partitions.csv> |
| 工具链要求 | 指南写明 ESP-IDF **5.5.3**。`dependencies.lock` 里的 `idf.version` 也是 5.5.3 |

厂商初始化表按 MIT 引用，版权 FoloToy 2026，全文约束见上游 `LICENSE`。

## 已采用的公开参数

| 项目 | 值 |
| --- | --- |
| LCD CS / SCLK / MOSI / DC | GPIO 1 / 8 / 9 / 20 |
| LCD RST | -1，软复位 SWRESET |
| 背光 | GPIO21，LEDC 5 kHz，10 bit |
| SPI | SPI2，80 MHz，mode 0，只有 MOSI |
| 像素 | RGB565，RGB 顺序 |
| 反色 | `INVON`（`BSP_LCD_INVERT_COLOR = 1`） |
| gap | (0, 0) |
| 镜像 | X/Y 都关闭 |
| 按键 | GPIO0 = ADC1 通道 0，外部 10 kΩ 上拉，不是数字有效电平 |
| UP | 约 0 mV，窗口 `[0, 150)` |
| DOWN | 约 300 mV，窗口 `[150, 447)` |
| OK | 约 595 mV，窗口 `[447, 1900)` |
| 松开 | 约 3300 mV，`>= 1900` |
| 确认 / 锁定 / 长按 | 40 ms / 120 ms / 500 ms |
| 控制台 | USB Serial/JTAG，GPIO18/19。不用 UART0，因为默认 TX 是 GPIO21，和背光冲突 |
| Flash | 产品规格 8 MB，无 PSRAM |
| NFC | 被动 NTAG213，不接 MCU |
| 音频 | ES8311 在 I2C0 / I2S0，本期不初始化 |

按键有效状态是电压窗口，不是低电平 GPIO。ADC 校准失败时固件返回无效电压，逻辑层把负数当成没有按键，避免把 0 当成 UP。内部上拉不能代替板上的 10 kΩ。

## 分区：候选，不是现场读数

官方演示 `partitions.csv`：

```text
nvs,       data, nvs,     0x9000,  0x6000
phy_init,  data, phy,     0xf000,  0x1000
factory,   app,  factory, 0x10000, 0x7F0000
```

历史说法是应用分区在 `0x10000`、大小 `0x300000`。它和官方表的**偏移相同，长度不同**。这两份都不是这台工牌上读出来的分区表，都不能当成已验证。

本工程用官方演示表给链接器一个候选地址，这样 ELF 能生成。应用体积必须同时小于 `0x300000` 和 `0x7F0000`，避免日后若核实到较短分区时镜像放不下。构建脚本拒绝 `flash` 和 `erase`。不要运行 `idf.py flash`、`idf.py erase-flash` 或任何会写 bootloader、分区表、NVS、Wi-Fi 校准、card id 的命令。

首次启动不调用 `nvs_flash_init` / `nvs_flash_erase`，也不启动 Wi-Fi 或蓝牙。
