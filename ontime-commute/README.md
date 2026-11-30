# 无尽公路

给 FoloToy AI Passport（ESP32-C3，240×320，三颗按键）的离线通勤小游戏。固件基于 [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport) `488beda` 的板级支持包，ESP-IDF 5.5.x 与 LVGL 9。BLUFI 配网来自该仓库 `demo/blufi-provisioning`（`9c039cc`）。

《无尽公路》是一款运行在 FoloToy AI Passport 上的伪 3D 道路游戏。选择汽车、电动车或步行，再进入无尽模式或比赛模式。玩家可以在本向车道间变道、超越不同车型的同向 NPC、躲避密集障碍，并遵守限速和红绿灯；短按上/下键变道，长按上键加速、长按下键减速。超速会触发警车提醒，湖畔公路、城市、乡村、高速和桥梁场景循环出现。连续三次碰撞或撞上施工封挡会结束本局，重开和返回菜单按钮直接出现在道路画面上。游戏提示音固定开启；当前板级硬件未配置振动马达。

## 环境

- ESP-IDF **5.5.3**（锁文件要求 `>=5.5.3,<5.6`）
- 目标芯片 `esp32c3`
- 依赖由 `components/bsp/idf_component.yml` 与 `dependencies.lock` 固定

```bash
. /path/to/esp-idf-v5.5.3/export.sh
./tools/build.sh
```

`tools/build.sh` 先做字库检查和两组宿主 C 单元测试（含三种交通工具的碰撞/红绿灯矩阵、随机事件池和横穿行人命中窗口），全部通过后再执行 `idf.py build`、`idf.py merge-bin`，并写出 `dist/` 烧录文件。只编译应用也可以：

```bash
idf.py set-target esp32c3   # 首次
idf.py build
```

构建日志会打印 factory 分区剩余空间。应用必须小于 `0x300000`（3MB）。

## 烧录

不要执行 `idf.py erase-flash`，也不要擦除或写入 `cardid`。本机没有接开发板时只编译，不要刷机。

推荐使用自动构建和安全刷写脚本；它会先运行字库与逻辑测试、构建并校验 APP 镜像，显示目标端口和哈希后要求输入 `FLASH`，只写 `0x10000` APP 分区，最后读回并核对 SHA-256：

```bash
./tools/build_and_flash.sh /dev/cu.usbmodem101
```

也可先只编译和测试，不连接设备：`./tools/build.sh`。自动脚本不会烧录整片镜像，不写 bootloader、分区表、NVS/Wi-Fi 设置或 `cardid`。

| 文件 | 地址 | 说明 |
|---|---|---|
| `dist/ontime-commute-app.bin` | `0x10000` | 只更新应用程序。推荐。不改 nvs、phy_init、cardid |
| `dist/ontime-commute-full.bin` | `0x0` | 含引导程序和分区表。会重写 nvs，已保存的 Wi-Fi 会丢；自动脚本不会使用此文件 |

完整镜像在 `cardid`（`0x356000`）之前结束，正常烧录不会碰到身份分区。分区表与出厂 8MB 备份一致，factory 固定为 `0x10000` / `0x300000`。

Mac 上常见端口是 `/dev/cu.usbmodem101`（USB Serial/JTAG，`0x303a:0x1001`）。

```bash
esptool.py --chip esp32c3 -p /dev/cu.usbmodem101 -b 460800 \
  write_flash 0x10000 dist/ontime-commute-app.bin
```

完整镜像：

```bash
esptool.py --chip esp32c3 -p /dev/cu.usbmodem101 -b 460800 \
  write_flash 0x0 dist/ontime-commute-full.bin
```

大小和 SHA-256 见 `dist/flash-info.txt`。

## 联网

游戏本身不访问服务器。没网、配网失败、Wi-Fi 栈启动失败，都不会卡住开机画面。

刷入本固件后，**官方 FoloToy App / 小程序的账号绑定不能用**。那套 GATT 和签名是专有协议，这个项目没有实现，也不要去仿造。

可以用下面两种方式把板子连上 2.4GHz Wi-Fi：

1. USB 串口（提示符 `ontime>`）
2. BLUFI，广播名 `BLUFI_FoloPassport`（EspBlufi 或 ESP Config）

串口命令不会打印密码：

```text
help
wifi <ssid> <password>
wifi_ssid
wifi_ssid <ssid>
wifi_pass
wifi_pass <password>
wifi_clear
prov
```

`wifi_pass` 不带参数时只回答“已保存”或“空”。设置页只读显示 `cardid` 分区里 `folotoy-key` / `DeviceKey` 的序列号，读失败显示“未读取”，不会格式化该分区。

## 按键

电压从低到高对应板级的上、下、确定。游戏里：

| 按键 | 作用 |
|---|---|
| 上 | 菜单上一项；行驶时短按向左变道，长按持续加速 |
| 确定 | 进入/选定；行驶时按住制动，绿灯后按确认起步，长按暂停 |
| 下 | 菜单下一项；行驶时短按向右变道，长按持续减速 |

道路按循环路线无限延伸，HUD 显示当前里程、速度和比赛超车数。行人横穿、施工封道、散落物、坑洼、积水、车辆开门和同向车辆持续提供躲避目标；速度超过限速后警车会短暂出现并提示减速。连续碰撞三次或撞上施工封挡后，画面会显示本局里程、重新开始和返回菜单选项。汽车驾驶舱在制动时显示脚踩刹车，红色尾灯同步点亮；电动车和步行保留各自角色视角。游戏提示音固定开启。

## P0 里有什么

游戏有无尽驾驶和比赛两种模式。纯 C 行驶状态机由 `main/ride_logic.c` 实现，LVGL 道路、车流和 HUD 由 `main/ride_view.c` 绘制。

怎么通关写在 `PLAYTEST.md`。界面文字全部走同一套 14px 中文字体，不会把占位词「示例」画到屏幕上。
