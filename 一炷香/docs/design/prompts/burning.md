# 燃烧页

## 页面定位

「一炷香」在 FoloToy AI Passport 上的基准页。240×320 竖屏，用户正在专注，屏幕上只看见一皿一香和缓缓上升的青烟。本页用来验证构图、留白和信息层级，不是宣传海报。

## 视觉约束

- 平台：嵌入式掌机全屏界面，比例 3:4，参考尺寸 240×320。
- 底色：纸地青绿 `#E1EAE3` 过渡到香案浅场 `#F2F5F0`。
- 文字色：标题松绿 `#1A3F31`，时间与辅助 `#5E7268`。
- 香身 `#7A442C` / `#A18763`，灰头 `#606046`，火芯 `#E08A3C`。
- 皿：青釉沿 `#89A495`，暗部 `#455E53`，沙色心 `#D0CEB6`。
- 烟 `#DDE1DD`，低对比但可见。
- 平面插画，柔和顶光，无硬投影，几乎无透视。
- 生图阶段画面内不得出现任何文字、字母、数字、水印、logo。

## 布局与组件

- 顶部 y=0–140：只留烟的上升空间，空、静。
- 中部：一根细香立在屏幕中轴 x=120。本状态为燃烧中段，香已烧去约一半，火芯大约在画面垂直中线附近。
- 火芯很小，暖橙，下方有很短的灰褐色焦段，再往下是未燃的褐香。
- 青烟从火芯向上，一到两条细软的 S 形烟缕，摆幅很小，一直升到接近顶边。
- 下部：浅圆皿托住香根，皿下只有淡淡接触影。
- 底边预留约 24 像素给后期排版的「12:36」，生图时保持干净。

## 状态

- `default`：已批准的燃烧中段静态基准，`burning-v1`。持续冒烟、火芯起伏与香身缩短的动效预览见 `prompts/pages/burning-motion.md`，`approved: false`。
- `paused`：同一构图与香长，无火无烟，冷灰香头；底栏冻结「12:36」，其下「已暂停 · 确认续燃」。见 `burning-paused-v1`，`approved: false`。
- `igniting`：从满长未燃香点燃的过渡，不成单独页面，见 `prompts/pages/igniting.md`。
- 燃尽为独立已尽页，不在本页重画。

## 图像生成提示词

A full-screen embedded-device UI panel, portrait 3:4, exactly one scene filling the entire frame. Calm Chinese incense desk illustration for a handheld focus timer, not a poster, not a marketing mockup, not a phone.

Flat soft illustration, large negative space. Background is pale sage paper #E1EAE3 fading into a slightly lighter field #F2F5F0 in the center. No texture noise, no paper grain overload, no photorealism.

In the horizontal center, a single very thin upright incense stick stands in a shallow celadon bowl. The stick is mid-burn: about half of its original height remains. The burning tip sits near the vertical middle of the canvas. A tiny warm ember (#E08A3C with a softer #F3C07A core) glows at the tip, only a few pixels wide, with a short gray-brown ash segment just below, then a slender brown stick (#7A442C / #A18763) going down into the bowl.

The bowl is a low, wide, shallow dish, celadon glaze rim #89A495, darker underside #455E53, sandy beige well #D0CEB6. A very soft, faint contact shadow sits under the bowl. No table edge, no room, no furniture, no hands, no characters.

From the ember, one or two delicate wisps of pale gray-green smoke (#DDE1DD) rise in a slow, elegant S-curve toward the top of the frame, low contrast against the sage background but still visible, thin like a single thread of silk. The upper third of the image is almost empty except for smoke. The very bottom 8 percent of the image is empty pale field, reserved for later typography, with no objects.

Soft overhead lighting, no hard shadows, no bloom, no lens flare, no particles, no spark trails, no fire tongues. Clean vector-like edges. Entire frame is the device screen itself.

## 反向限制

No text, no letters, no numbers, no typography, no watermark, no logo, no app name, no slogan.
No smartphone bezel, no rounded phone mockup, no status bar, no home indicator, no buttons, no icons, no sliders, no progress bars, no cards, no lists.
Do not copy any commercial app layout or slogan. Do not add temples, people, rooms, windows, flowers, or extra incense sticks.
No 3D render, no cinematic contrast, no neon, no gold luxury frame, no heavy smoke clouds, no realistic fire.
No garbled characters, no watermarks, no frames inside frames.

## 验收记录

- 已生成底板 `assets/pages/burning-v1-source.jpg`（864×1152），无文字、无手机框，香在中轴，烟可辨。
- 后期排版 14px `#5E7268`「12:36」居中于 y≈304，导出 `burning-v1.png`（240×320）与 `burning-v1@3x.png`（720×960）。
- 人工检查：火芯与浅皿清晰，底部数字低于香的视觉权重；香为燃烧中段。
- `approved: true`。用户于 2026-11-18 确认燃烧页构图，样式契约同时冻结。静态基准本身不变。
- 2026-11-18 追加持续燃烧动效预览（循环 GIF、加速 GIF、关键帧），见 `burning-motion.md`，`approved: false`，不覆盖本页已批准图。
