# 字体子集

界面汉字和数字都来自同一套衬线：

- 文件：Noto Serif SC Regular（Noto Serif CJK 简体子集，不是 Noto Sans）
- 版本：noto-cjk Serif 2.003，`Serif/SubsetOTF/SC/NotoSerifSC-Regular.otf`
- 地址：<https://github.com/notofonts/noto-cjk/blob/Serif2.003/Serif/SubsetOTF/SC/NotoSerifSC-Regular.otf>
- sha256：`e8f396decc1f0963a016a989c3d8852e863d1350996f573860a80767c83a1cd3`
- 许可：SIL Open Font License 1.1，见 `assets/licenses/OFL-1.1.txt`

固件只嵌入 `src/yzx_font_data.c` 里的 14 / 16 / 20 px 点阵。字库原件不进仓库。

```bash
YZX_FONT_SERIF=/path/to/NotoSerifSC-Regular.otf python3 tools/gen_font.py
```
