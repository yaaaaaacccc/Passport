# 界面字体

`font_ui_14.c` 是 14px、1bpp、不压缩的 LVGL 字体。

- ASCII `U+0020`–`U+007E` 与间隔号 `·` 来自 DejaVu Sans
- GB2312 一级汉字 3755 字，以及 `：，。（）★`，来自 Noto Sans CJK SC（SIL Open Font License 1.1）

所有界面标签都强制使用这一个 `font_ui_14`，包含未选中状态。生成命令见 `tools/gen_font.sh`。
