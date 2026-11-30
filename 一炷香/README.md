# 一炷香

FoloToy AI Passport（ESP32-C3）上的嵌入式番茄钟。竖屏 240×320，三颗实体键，全中文。默认 25 分钟，可在 5–90 分钟之间按 5 分钟调整，15 / 25 / 30 / 45 / 60 都在这个刻度上。

本期没有联网、账号、声音、NFC，也**不会烧录**。交叉编译只生成应用镜像，供以后在读过本机分区表之后人工决定要不要写入。

## 状态

| 状态 | 画面 | 操作 |
| --- | --- | --- |
| 待燃 | 满香，顶栏「一炷香」，底栏「25 分钟」 | 上/下只在 15、25、30、45、60 间切换；OK 进入设时 |
| 设时 | 满香，左右「−5 / +5」 | 上 +5，下 −5，范围 5–90；OK 点燃；长按 OK 回待燃且保留刚选的时长 |
| 点燃 | 约 800 ms，满香上出现炭心，后半段起烟 | 短按无效；长按 OK 取消，不记完成 |
| 燃烧 | 香按剩余缩短，烟从当前香头升起 | OK 暂停；上/下无效；长按 OK 熄灭，不记完成 |
| 暂停 | 烟约 1 秒散尽，香长冻结 | OK 用约 320 ms 在当前香头重新点亮火芯；长按 OK 熄灭 |
| 已尽 | v4 灰堆和短香头，「一炷香已尽」 | OK 按同一时长再燃；DOWN 去设时；UP 无效果；长按 OK 回待燃 |

长按约 0.8 秒，和交互稿的建议一致，比官方 BSP 演示的 500 ms 长。自然燃尽才把完成次数加一。上次时长写在 NVS 命名空间 `yzx` 的 `minutes`，失败时不擦除整块 NVS。

点燃、烟的摆动和暂停消退是可调常量（`include/yzx_config.h` 里的 `YZX_IGNITE_MS`、`YZX_SMOKE_*`、`YZX_PAUSE_FADE_MS`），方便以后对着实机改。这些动效**没有**被标成视觉定稿。燃烧页和燃尽页 v4 的构图（纸底、浅炉、细香、炉下时间、燃尽文案）按已看到的画面实现。

几何说明在 [docs/GEOMETRY.md](docs/GEOMETRY.md)。和契约不一致的取舍在 [docs/CONFLICTS.md](docs/CONFLICTS.md)。`tip-y-burned = 276` 不作为绘制坐标。暂停排版和点燃过渡没有标成已批准。

## 板子和工具链

引脚、SPI、反色、gap、按键电压窗口的出处在 [docs/HARDWARE.md](docs/HARDWARE.md)。来源是 FoloToy 公开仓库提交 `e85197d56abe92c35a1cfb84fad85fba2545c9cc`，工具链是该仓库指定的 **ESP-IDF v5.5.3**。

本机实测锁定的版本：

- ESP-IDF v5.5.3
- `riscv32-esp-elf-gcc` (crosstool-NG esp-14.2.0_20251107) 14.2.0
- 主机 gcc 13.3.0，Python 3.12，Pillow 10.2（Debian `python3-pil`）

官方演示分区是应用区 `0x10000`、长度 `0x7F0000`。历史说法是同一偏移、长度 `0x300000`。两份都不是这台工牌的现场读数。当前应用镜像 547568 字节（0x85af0），小于 `0x300000`，也小于 `0x7F0000`。体积够用并不构成烧录许可。

安装 IDF 的步骤以官方指南为准：<https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.zh_CN.md>

```bash
mkdir -p "$HOME/esp"
git clone --depth 1 --branch v5.5.3 --shallow-submodules --recursive \
    https://github.com/espressif/esp-idf.git "$HOME/esp/esp-idf-v5.5.3"
cd "$HOME/esp/esp-idf-v5.5.3"
./install.sh esp32c3
```

## 主机测试和预览

逻辑（计时、暂停续燃、燃尽、毫秒回绕、按键消抖和长按）和 240×320 渲染器是同一份 C。预览程序链接这份渲染器，不是另画一套。

```bash
sudo apt install -y gcc make python3-pil
make test
make preview
python3 tools/pack_images.py png preview-frames/paused.ppm preview-paused.png
python3 tools/pack_images.py png preview-frames/burning.ppm preview-burning.png
python3 tools/pack_images.py png preview-frames/burned.ppm preview-burned.png
python3 tools/pack_images.py gif preview-frames preview-smoke.gif 200
```

`make preview` 会生成暂停、燃烧、燃尽，以及把香长冻在 12:36、只循环烟和炭心的 36 帧（7.2 秒）。GIF 的每帧时长是 200 ms。

## 交叉编译

```bash
./tools/build_firmware.sh
```

脚本拒绝参数里带 `flash`、`erase` 或 `monitor` 的调用。构建结束时 IDF 会在日志里打印一条 `esptool write_flash`，那是它自己的提示，**不要执行**。它会从 `0x0` 写 bootloader、从 `0x8000` 写分区表。本工程没有读过这台设备的分区，不能改 bootloader、分区表、NVS、Wi-Fi 校准或 card id。

成功后的应用镜像：

- `firmware/build/yizhuxiang.elf`
- `firmware/build/yizhuxiang.bin`

静态内存见 [docs/MEMORY.md](docs/MEMORY.md)。

## 资源

`tools/gen_font.py` 从文泉驿微米黑和 Noto Sans 光栅化界面用字，写出 `src/yzx_font_data.c`。`host/preview emit-rle` 用同一个背景绘制函数生成 `src/yzx_bg_rle.c`。许可和文件哈希在 [assets/FONT_SOURCES.md](assets/FONT_SOURCES.md) 与 [assets/NOTICE](assets/NOTICE)。

背景里没有香、烟、时间和汉字，避免双香、烟影和时间重影。

## 设计输入

任务里的设计压缩包在这台构建机上没有挂进文件系统，没法解压 GDD / PRD。状态、文案和几何是按任务说明，以及同时给出的燃烧页、燃尽页 v4、持续燃烧动效参考实现的。燃尽文案使用画面上的「一炷香已尽」和「确认再燃 · 向下改时」。
