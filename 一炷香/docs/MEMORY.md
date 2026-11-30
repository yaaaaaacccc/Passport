# 内存和 Flash

无 PSRAM。主循环不分配堆。画面按 16 行从 Flash 里的 RGB565 抄到静态条带（7680 字节），叠上香、烟、火芯和字，再送 SPI。两张底板是缩好的源图，不做整屏解码。

ESP-IDF v5.5.3，`idf.py size`：

| 区域 | 占用 |
| --- | --- |
| Flash rodata | 370380 B |
| Flash code `.text` | 117662 B |
| DRAM 合计 | 78430 B（约 24.4%，剩余 242866 / 321296） |
| DRAM `.bss` | 19304 B |
| 应用镜像 | 547568 B（0x85af0） |

只读数据变大，是因为两张 240×320 RGB565 底板在 Flash 里。`0x85af0` 仍小于未核实的 `0x300000`，也小于官方演示分区 `0x7F0000`。

应用会调用 `nvs_flash_init` 和命名空间 `yzx`。链接结果里没有 `nvs_flash_erase`，也没有 `esp_wifi_init`。
