#ifndef YZX_CONFIG_H
#define YZX_CONFIG_H

/*
 * 几何从真实源图缩到 240×320 后量得，不是上一版仿画的椭圆。
 * 见 docs/GEOMETRY.md。tip-y-burned=276 仍不作为绘制坐标。
 * 续燃、烟和点火节拍可调，暂停页和点燃过渡不标成已批准。
 */

#define YZX_SCREEN_W 240
#define YZX_SCREEN_H 320
#define YZX_STRIP_H 16
#define YZX_CX 120

/* burning-v1.png 与 idle 源图实测。 */
#define YZX_TIP_Y_FULL 96
#define YZX_TIP_Y_MID 173
#define YZX_STICK_BASE_Y 240
#define YZX_SAND_Y 248
#define YZX_BOWL_TOP_Y 234
#define YZX_BOWL_BODY_Y 256
#define YZX_DOC_TIP_Y_BURNED 276
/* 12:36 / 25:00 的已过比例：744/1500。用它把满长和中段两个批准锚点连起来。 */
#define YZX_ANCHOR_ELAPSED 744u
#define YZX_ANCHOR_DURATION 1500u

#define YZX_TITLE_X 12
#define YZX_TITLE_BASELINE 30
#define YZX_EPITAPH_BASELINE 67
#define YZX_DURATION_BASELINE 296
#define YZX_HINT_BASELINE 313
#define YZX_TIME_BASELINE 308
#define YZX_PAUSE_TIME_BASELINE 304
#define YZX_PAUSE_STATUS_BASELINE 316

#define YZX_INK_R 26
#define YZX_INK_G 63
#define YZX_INK_B 49
#define YZX_SECONDARY_R 94
#define YZX_SECONDARY_G 114
#define YZX_SECONDARY_B 104
#define YZX_STICK_R 139
#define YZX_STICK_G 113
#define YZX_STICK_B 69
#define YZX_ASH_HEAD_R 96
#define YZX_ASH_HEAD_G 96
#define YZX_ASH_HEAD_B 70
#define YZX_COLD_TIP_R 132
#define YZX_COLD_TIP_G 123
#define YZX_COLD_TIP_B 103
#define YZX_SMOKE_R 176
#define YZX_SMOKE_G 186
#define YZX_SMOKE_B 176
#define YZX_EMBER_R0 147
#define YZX_EMBER_G0 58
#define YZX_EMBER_B0 23
#define YZX_EMBER_R1 184
#define YZX_EMBER_G1 73
#define YZX_EMBER_B1 29
#define YZX_EMBER_CORE_R 224
#define YZX_EMBER_CORE_G 140
#define YZX_EMBER_CORE_B 60

#define YZX_MIN_MINUTES 5
#define YZX_MAX_MINUTES 90
#define YZX_STEP_MINUTES 5
#define YZX_DEFAULT_MINUTES 25
#define YZX_PRESET_COUNT 5

#define YZX_KEY_CONFIRM_MS 40u
#define YZX_KEY_HOLD_MS 120u
/* 交互稿建议长按约 0.8 秒。BSP 演示是 500ms，这里按交互稿。 */
#define YZX_KEY_LONG_MS 800u
#define YZX_KEY_REPEAT_MS 200u

#define YZX_IGNITE_MS 800u
#define YZX_IGNITE_SMOKE_DELAY_MS 440u
#define YZX_RELIGHT_MS 320u
#define YZX_PAUSE_FADE_MS 1000u
#define YZX_BURNOUT_SMOKE_MS 1500u
#define YZX_SMOKE_LOOP_MS 7200u
#define YZX_SMOKE_H_PX 78
#define YZX_SMOKE_SWAY_PX 10
#define YZX_EMBER_PERIOD_MS 1800u
#define YZX_FRAME_MS 100u
#define YZX_BOUND_FLASH_MS 160u

_Static_assert(YZX_SCREEN_H % YZX_STRIP_H == 0, "strip");
_Static_assert(YZX_TIP_Y_FULL < YZX_TIP_Y_MID, "full tip is above the mid pose");
_Static_assert(YZX_TIP_Y_MID < YZX_STICK_BASE_Y, "mid stick stays above the sand");
_Static_assert(YZX_STICK_BASE_Y <= YZX_SAND_Y, "stick ends at the sand, not inside the bowl");
_Static_assert(YZX_DOC_TIP_Y_BURNED > YZX_BOWL_BODY_Y, "276 is below the measured bowl");
_Static_assert(YZX_TIME_BASELINE > YZX_BOWL_BODY_Y, "time sits under the bowl");

#endif
