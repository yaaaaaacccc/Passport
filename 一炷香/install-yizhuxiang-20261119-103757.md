# 一炷香固件安装记录

- 时间：2026-11-19 10:31–10:37 CST（Asia/Shanghai）
- 电脑：chenchadeMini（machineId 115671b6-aecd-4472-bcdf-2ec65135fb74，已在线）
- 只部署已构建固件，未改代码、未重新编译
- 固件：/Users/chencha/Downloads/一炷香/artifacts/yizhuxiang.bin（最新修正版，不是旧首版 218576B）
- 对应 ELF：同目录 yizhuxiang.elf（sha256 0ec9e580bd9b090bf68c5ab0b0cbca4a27c1825397dff8e041d5fd25ba3ff072），启动日志 ELF file SHA256 前缀 0ec9e580b 与之一致

## 设备（本次重新识别，唯一候选）

- 串口：/dev/cu.usbmodem101
- USB：Espressif USB JTAG/serial debug unit，序列号 4C:11:AE:2F:73:BC
- 芯片：ESP32-C3（QFN32）revision v1.1
- 特性：WiFi, BLE, Embedded Flash 8MB (XMC)，晶振 40MHz
- MAC：4c:11:ae:2f:73:bc
- Flash ID：manufacturer 0x20，device 0x4017，容量 8MB
- Secure Boot：Disabled；Flash Encryption：Disabled
- 未修改 eFuse 或安全状态

## 现场分区表（本轮从 0x8000 读出，未改写）

- nvs      data/nvs      0x9000    0x5000
- otadata  data/ota      0xe000    0x2000
- factory  app/factory   0x10000   0x300000   ← 唯一 APP 分区，本次写入目标
- cardid   data/nvs      0x356000  0x4000
- coredump data/coredump 0x35a000  0x10000

otadata 两个副本 CRC 均无效，引导使用 factory。未修改 otadata，也无需改引导即可启动 factory。

## 写入前备份（当前海岛塔防完整 APP + 分区表，已核对可读与 sha256）

目录：/Users/chencha/Downloads/一炷香/flash-backup-before-yizhuxiang-20261119-103157

- partition-table-0x8000.bin  4096     sha256 538af731a149ca7fd5eeae754345b586e05851aff122082ef353dfde61e5df93
- otadata-0xe000.bin          8192     sha256 f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0
- factory-app-0x10000.bin     3145728  sha256 8c09267507dd94a7b3ba068e80b8ab057d6fd3ac150b68a5fc4b8ebdea41f7cb

完整分区备份 sha 与 525056 字节海岛镜像 sha 不同，符合预期。备份文件前 525056 字节 sha256 为 4b9fbd33f8105bc974101bf10413ba93e62c7f009161ef7c7481fa6886de4242，与此前安装的海岛塔防应用镜像一致；image_info 校验和 6f、validation hash bbbd7fc6... 有效。

既有备份未删除，包括：
/Users/chencha/Downloads/ai-passport-island-defense/.work/flash/backup-before-island-defense-20261119-093215

## 镜像核验（写入前）

- 大小 547568 字节（<= 0x300000）
- sha256 fe1efffc31b652be3ef0864093ebf8de472955f3a30be3ee94963901a351a5de
- image_info：ESP32-C3，6 段，Checksum ae valid，Validation Hash 6de7c9982ca681cf5d85feff57f28592ca7423ef27b008e2622a08c64db2f5ef valid
- 镜像头 flash_mode=0x2、flash_size_freq=0x3f，与现场原 APP 头一致
- 未使用 merged 或整包自动烧录

## 写入（仅 APP）

- 工具：既有隔离环境中的 esptool.py v4.7.0
- 命令要点：write_flash --flash_mode keep --flash_freq keep --flash_size keep 0x10000 yizhuxiang.bin
- 写入地址：0x10000
- 写入大小：547568 字节（压缩传输 161812）
- 擦除范围（扇区对齐，仅覆盖本镜像）：0x00010000–0x00095fff
- 未执行 erase-flash；未写 bootloader / 分区表 / NVS / otadata / cardid / WiFi
- 未预先改写或清空 NVS（固件可自行在 yzx 命名空间记录 minutes）
- write 时 Hash of data verified；随后 verify_flash：verify OK (digest matched)
- 之后复位

## 启动串口（无实机画面，不能代替看屏或按键验证）

12 秒采集到一次正常启动，无重启循环。关键行：

- app_init Project name: yizhuxiang；ESP-IDF v5.5.3；Chip rev v1.1
- ELF file SHA256: 0ec9e580b...（与 artifacts/yizhuxiang.elf 一致）
- yizhuxiang: 一炷香启动。候选分区未做现场核实，本程序不会擦除或烧录。
- yzx_lcd: ST7789P3 240x320 SPI2 80000000 Hz mode 0 invert 1 gap 0,0 mirror off（显示初始化成功）
- yzx_key: 三键 ADC GPIO0 衰减 12dB，窗口与官方 BSP 相同，外部 10k 上拉
- yizhuxiang: free heap 299484 largest 163840
- 仅一次 rst:0x15 (USB_UART_CHIP_RESET) / 一次 ESP-ROM 头，来自本次复位，不是循环
- 无 panic / guru meditation / abort，无 SPI 初始化失败，无按键不可用

串口已关闭并释放 /dev/cu.usbmodem101。未看见屏幕，未验证按键手感。完整日志：同备份目录 serial-after-reset-*.txt

## Flash 是否改变

是，仅 factory APP 分区中 0x10000–0x95fff。bootloader、分区表、otadata、nvs、cardid、coredump 未写。

## 下一步

请在设备屏幕上确认「一炷香」待燃画面，并用上/下/OK 试设时与点燃。若需恢复海岛塔防，用本备份目录中的 factory-app-0x10000.bin 按同样 APP-only 方式写回 0x10000（不要用 merged 镜像）。
