#ifndef MW_SESSION_H
#define MW_SESSION_H

#include "mw_config.h"
#include "mw_keys.h"

#include <stdint.h>

typedef enum {
    MW_SCR_IDLE     = 0, /* 01 待机预设页 */
    MW_SCR_CUSTOM   = 1, /* 02 自定义调时页 */
    MW_SCR_RUNNING  = 2, /* 03 烹饪中 · 正常火候 */
    MW_SCR_WARNING  = 3, /* 04 临近出锅 · 最后10% */
    MW_SCR_PAUSED   = 4, /* 05 暂停保温态 */
    MW_SCR_FINISHED = 5, /* 06 到点响铃 · 整锅晃动 */
} mw_screen_t;

typedef enum {
    MW_SFX_NONE = 0,
    MW_SFX_TICK,
    MW_SFX_IGNITE,
    MW_SFX_PAUSE,
    MW_SFX_WARN,
    MW_SFX_RESET,
    MW_SFX_ALARM_STOP,
} mw_sound_t;

typedef struct {
    const char *name;
    uint16_t default_sec;
} mw_preset_t;

typedef struct {
    mw_screen_t screen;
    uint8_t preset_idx;       /* 0..4 */
    uint16_t custom_sec;      /* persisted custom duration in seconds */

    /* Custom editor working copy */
    uint8_t edit_min;         /* 0..99 */
    uint8_t edit_sec;         /* 0..59 */
    uint8_t edit_field;       /* 0 = minutes (1/2 分), 1 = seconds (2/2 秒) */

    /* Active countdown */
    uint32_t total_ms;
    uint32_t remaining_ms;
    uint32_t last_tick_ms;
    uint32_t anim_ms;         /* monotonic animation clock */

    /* Lid-lift closing animation when leaving 06 -> 01 */
    uint32_t closing_ms;      /* >0 while playing 掀盖散香 */

    /* Hardware status mirrored into view */
    int8_t battery_pct;       /* 0..100, or -1 if unavailable */
    uint8_t audio_on;         /* 1 = speaker active */

    /* Pending one-shot sound effect for firmware audio task */
    mw_sound_t pending_sfx;
} mw_session_t;

typedef struct {
    mw_screen_t screen;
    uint8_t preset_idx;
    const char *dish_name;
    uint32_t total_ms;
    uint32_t remaining_ms;
    uint8_t edit_min;
    uint8_t edit_sec;
    uint8_t edit_field;
    uint32_t anim_ms;
    uint32_t closing_ms;
    int8_t battery_pct;
    uint8_t audio_on;
} mw_view_t;

const mw_preset_t *mw_get_preset(uint8_t idx);
void mw_session_init(mw_session_t *s);
void mw_session_restore(mw_session_t *s, uint8_t preset_idx, uint16_t custom_sec);
void mw_session_sync(mw_session_t *s, uint32_t now_ms);
void mw_session_tick(mw_session_t *s, uint32_t now_ms);
void mw_session_on_key(mw_session_t *s, mw_key_event_t ev);
void mw_session_view(const mw_session_t *s, mw_view_t *out);
mw_sound_t mw_session_take_sfx(mw_session_t *s);

#endif
