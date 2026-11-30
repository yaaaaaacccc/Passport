#ifndef YZX_SESSION_H
#define YZX_SESSION_H

#include <stdint.h>

#include "yzx_keys.h"

typedef enum {
    YZX_COLD = 0,
    YZX_SETTING,
    YZX_IGNITING,
    YZX_RELIGHT,
    YZX_BURNING,
    YZX_PAUSED,
    YZX_BURNED
} yzx_phase_t;

typedef struct {
    yzx_phase_t phase;
    uint8_t minutes;
    uint32_t duration_ms;
    uint32_t remaining_ms;
    uint32_t anim_ms;
    uint32_t ignite_ms;
    uint32_t fade_ms;
    uint32_t flash_ms;
    uint32_t completions;
} yzx_view_t;

typedef struct {
    yzx_phase_t phase;
    uint8_t minutes;
    uint32_t duration_ms;
    uint32_t active_ms;
    uint32_t anim_ms;
    uint32_t ignite_ms;
    uint32_t fade_ms;
    uint32_t flash_ms;
    uint32_t last_ms;
    uint32_t completions;
    uint8_t synced;
} yzx_session_t;

void yzx_session_init(yzx_session_t *s);
void yzx_session_set_minutes(yzx_session_t *s, uint8_t minutes);
void yzx_session_sync(yzx_session_t *s, uint32_t now_ms);
void yzx_session_tick(yzx_session_t *s, uint32_t now_ms);
void yzx_session_on_key(yzx_session_t *s, yzx_key_event_t ev);
void yzx_session_view(const yzx_session_t *s, yzx_view_t *v);
const char *yzx_phase_name(yzx_phase_t phase);
void yzx_format_clock(uint32_t remaining_ms, char out[6]);
void yzx_format_minutes(uint8_t minutes, char out[16]);

#endif
