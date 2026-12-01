#ifndef MW_CONFIG_H
#define MW_CONFIG_H

#include <stdint.h>

/* 240x320 vertical ST7789P3 TFT with R30 physical rounded corners */
#define MW_SCREEN_W         240
#define MW_SCREEN_H         320
#define MW_STRIP_H          32

/* Layout vertical zones (matching ai_passport_ui.html Redline) */
#define MW_TOP_BAR_H        40
#define MW_STAGE_Y          40
#define MW_STAGE_H          186
#define MW_DOCK_Y           226
#define MW_DOCK_H           78
#define MW_BOTTOM_PAD       16

/* Frame pacing (~30 FPS for fluid flames, steam & pot shake) */
#define MW_FRAME_MS         33u

/* Button ADC voltage windows (mV) from FoloToy AI Passport BSP */
#define MW_KEY_UP_MAX_MV    150
#define MW_KEY_DOWN_MAX_MV  447
#define MW_KEY_OK_MAX_MV    1900

/* Button timing (ms) */
#define MW_KEY_DEBOUNCE_MS  35u
#define MW_KEY_LONG_MS      1000u   /* Design spec: OK long press = 1.0s */
#define MW_KEY_REPEAT_DELAY 420u    /* UP/DOWN hold repeat initial delay in Custom mode */
#define MW_KEY_REPEAT_RATE  110u    /* UP/DOWN hold repeat interval */

/* Presets (5 presets matching ai_passport_ui.html) */
#define MW_PRESET_COUNT     5
#define MW_PRESET_CUSTOM_IDX 4

/* Timer bounds */
#define MW_CUSTOM_MAX_MIN   99
#define MW_RUNNING_MIN_SEC  10      /* DOWN -1min floors at 10s */
#define MW_WARN_MAX_SEC     15      /* Warning enters at <10% OR <=15s */
#define MW_FINISH_CLOSE_MS  750u    /* Closing "掀盖散香" animation duration */

/* Exact RGB565 palette from ai_passport_ui.html */
#define MW_COL_BG           0x10A3u /* #121418 TFT pure charcoal black */
#define MW_COL_FLAME_OUTER  0xFAE3u /* #FF5E1A outer flame / accent orange */
#define MW_COL_FLAME_INNER  0xFE87u /* #FFD23F inner flame / gold */
#define MW_COL_FLAME_TIP    0xFF94u /* #FFF0A6 bright flame core */
#define MW_COL_WARN_AMBER   0xFDA0u /* #FFB703 warning amber */
#define MW_COL_ALERT_RED    0xF9C6u /* #FF3B30 finished alert red */
#define MW_COL_ALERT_WAVE   0xFB49u /* #FF6B4A sound wave orange-red */
#define MW_COL_PILOT_BLUE   0x3DF3u /* #38BDF8 pilot / keep-warm sky blue */
#define MW_COL_PILOT_CORE   0xE79Fu /* #E0F2FE pilot blue core */
#define MW_COL_POT_MID      0x4AAAu /* #4B5566 pot highlight */
#define MW_COL_POT_BODY     0x3A0Au /* #3B4252 enamel pot body gray */
#define MW_COL_POT_DARK     0x2146u /* #242A34 pot shadow */
#define MW_COL_POT_STROKE   0x5B0Eu /* #586375 pot outline */
#define MW_COL_LID_TOP      0x5B4Fu /* #5D687B lid highlight */
#define MW_COL_LID_BOT      0x3A09u /* #39414F lid base */
#define MW_COL_RIM          0x7412u /* #738096 lid rim & handles */
#define MW_COL_BRASS_LIGHT  0xEDC9u /* #E9B949 brass knob */
#define MW_COL_BRASS_DARK   0xB425u /* #B48628 brass stem */
#define MW_COL_STOVE_BASE   0x2126u /* #232730 stove base */
#define MW_COL_STOVE_CORE   0x31C8u /* #323845 burner core */
#define MW_COL_STOVE_RAIL   0x52CDu /* #525B6E grate rail */
#define MW_COL_WHITE        0xF7DFu /* #F8FAFC high-contrast white */
#define MW_COL_SLATE_200    0xE75Du /* #E2E8F0 */
#define MW_COL_SLATE_300    0xCEB9u /* #CBD5E1 */
#define MW_COL_SLATE_400    0x9517u /* #94A3B8 */
#define MW_COL_SLATE_500    0x63ACu /* #64748B */
#define MW_COL_SLATE_600    0x4AAAu /* #475569 */
#define MW_COL_EMERALD      0x3693u /* #34D399 battery green */
#define MW_COL_CARD_BG      0x18E4u /* #181C24 editor card */
#define MW_COL_PILL_BG      0x1905u /* #1C2029 pill fill */
#define MW_COL_ORANGE_TEXT  0xFC68u /* #FF8C42 */
#define MW_COL_ORANGE_PALE  0xFED5u /* #FED7AA */
#define MW_COL_AMBER_PALE   0xFEAEu /* #FCD34D */
#define MW_COL_SKY_PALE     0x7E9Fu /* #7DD3FC */
#define MW_COL_RED_PALE     0xFD14u /* #FCA5A5 */

#endif
