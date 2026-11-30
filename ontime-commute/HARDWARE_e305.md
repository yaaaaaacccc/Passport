# FoloToy AI Passport — 硬件与刷机约束（必须遵守）

目标设备：FoloToy AI Passport（不是手机、不是 TapTap Maker、不是 UrhoX）。

## 硬件

- ESP32-C3（QFN32，rev v1.1），8MB XMC flash，**无 PSRAM**
- 屏幕：ST7789，240×320 竖屏
- 音频：ES8311
- 按键：3 颗按在 ADC GPIO0 上（左 / 确认 / 右）+ 电源键；**没有触摸、没有滑动手势**
- USB-C：USB JTAG/serial，Mac 上常见为 `/dev/cu.usbmodem101`，vendor 0x303a product 0x1001
- 电池约 500mAh
- 本机 Wi-Fi MAC 示例：`4c:11:ae:2f:73:bc`；原厂 BLE MAC 示例：`4c:11:ae:2f:73:be`
- SN 示例：`4c11ae2f73bc`，身份存在 `cardid` 分区，命名空间 `folotoy-key`，键 `DeviceKey` / `HardwareVersion`

## 必须沿用的原厂分区表（从 8MB 备份 0x8000 读出）

不要改成更大的 factory 分区。必须与原厂一致，以便只刷 app 时不破坏身份和数据：

- nvs        0x9000    0x6000
- phy_init   0xf000    0x1000
- factory    0x10000   0x300000   ← 应用程序，上限 3MB
- imgstore   0x310000  0x20000
- imgframe   0x330000  0x26000
- cardid     0x356000  0x4000     ← 身份，禁止擦除、禁止写入
- imguser    0x35a000  0x20000
- audio      0x37a000  0x80000
- imgava     0x3fa000  0x100000

## 刷机产物（必须同时产出）

1. `ontime-commute-app.bin`：仅应用程序，从 **0x10000** 写入。这是推荐安装方式，不碰 nvs / phy_init / cardid。
2. `ontime-commute-full.bin`：`idf.py merge-bin` 的完整镜像，从 0x0 写入。文件不要短到需要 0xFF 填空隙也无所谓，但文档必须写清楚：完整写入会清空 nvs（Wi-Fi 等设置会丢），且不得设计成必须 erase-flash。
3. `flash-info.txt`：每个文件的写入地址、字节数、SHA-256。
4. 把 app 镜像控制在 factory 3MB 以内，并在构建日志里打印剩余空间。

**禁止** `erase-flash`。云端虚拟机没有这块 USB 板，**不要尝试刷机**，只编译并导出产物。

## 网络（上次自定义固件的教训，本次必须避免）

上次把预测固件整片写入后，设备无法再用官方小程序配网，用户明确要求这次不要再出现「装完不能联网」的问题。

必须做到：

- 游戏本身 **完全离线可玩**（不依赖服务器）。
- 同时完整保留 Wi-Fi STA 能力：
  - 串口命令：`wifi <ssid> <password>`、`wifi_ssid`、`wifi_pass`、`wifi_clear`、`prov`（启动 BLUFI）、`help`。密码不得打印到串口日志。
  - BLUFI 配网：广播名用 `BLUFI_FoloPassport`（或兼容名称），可用 EspBlufi / ESP Config 配网。
  - 设置页只读显示从 `cardid` 读出的 SN；不要覆盖 cardid。
- 不要实现、不要仿造官方 FoloToy 手机绑定协议（专有 GATT / 签名 token）。在 README 里用中文写清楚：刷自定义固件后官方 App/小程序绑定会不可用，但串口配网和 BLUFI 可以联网。
- 不要在启动时因为没网就卡住或黑屏。

## UI / 字体

- 全部中文标签强制使用同一套已烧录的中文字体（建议 DejaVu ASCII + GB2312 一级汉字 + 标点 `：，。·（）★`），字号统一（如 14px）。
- **禁止**给未选中项改用西文字体，否则会出现方框「豆腐字」。
- 不要在屏幕上画「示例」这种占位词。

## 技术栈

- 基于 github.com/FoloToy/ai-passport（参考提交 488beda 一带）和 ESP-IDF 5.5.x、LVGL、官方 BSP。
- 可参考 demo/blufi-provisioning 接入 BLUFI。
- 不要用 UrhoX，不要为 TapTap Maker 构建。这是 ESP-IDF 固件游戏。

## 输入映射（三键）

没有触摸。把设计文档里的点击/滑动改成按键：

- MapMode：左/右选择相邻路段或工具，确认键进入该路段或确认换车。
- 起步读秒：确认键在绿灯窗口内按下。
- 变道闪避：左/右键变道。
- 三选一（若 P0 做到交警）：左/确认/右对应三个选项。
- 出发页选工具、结算页重开：同样用左/右/确认。
