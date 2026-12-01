#include "mw_session.h"

#include <string.h>

static const mw_preset_t s_presets[MW_PRESET_COUNT] = {
    {"溏心蛋", 6 * 60},
    {"泡面",   3 * 60},
    {"饺子",   8 * 60},
    {"炖汤",  45 * 60},
    {"自定义", 5 * 60},
};

const mw_preset_t *mw_get_preset(uint8_t idx)
{
    if (idx >= MW_PRESET_COUNT) idx = 0;
    return &s_presets[idx];
}

static uint16_t current_preset_sec(const mw_session_t *s)
{
    if (s->preset_idx == MW_PRESET_CUSTOM_IDX) {
        return s->custom_sec > 0 ? s->custom_sec : 5 * 60;
    }
    return s_presets[s->preset_idx].default_sec;
}

static int in_warning_zone(uint32_t rem_ms, uint32_t total_ms)
{
    if (rem_ms == 0 || total_ms == 0) return 0;
    if (rem_ms <= (uint32_t)MW_WARN_MAX_SEC * 1000u) return 1;
    if (rem_ms * 10u < total_ms) return 1;
    return 0;
}

static void start_cooking(mw_session_t *s, uint32_t duration_sec)
{
    if (duration_sec == 0) duration_sec = 60;
    s->total_ms = duration_sec * 1000u;
    s->remaining_ms = s->total_ms;
    s->closing_ms = 0;
    s->screen = in_warning_zone(s->remaining_ms, s->total_ms)
                    ? MW_SCR_WARNING
                    : MW_SCR_RUNNING;
    s->pending_sfx = MW_SFX_IGNITE;
}

static void enter_custom(mw_session_t *s)
{
    uint16_t sec = current_preset_sec(s);
    uint16_t m = sec / 60u;
    if (m > MW_CUSTOM_MAX_MIN) m = MW_CUSTOM_MAX_MIN;
    s->edit_min = (uint8_t)m;
    s->edit_sec = (uint8_t)(sec % 60u);
    s->edit_field = 0;
    s->closing_ms = 0;
    s->screen = MW_SCR_CUSTOM;
    s->pending_sfx = MW_SFX_TICK;
}

void mw_session_init(mw_session_t *s)
{
    memset(s, 0, sizeof(*s));
    s->screen = MW_SCR_IDLE;
    s->preset_idx = 0;
    s->custom_sec = 5 * 60;
    s->total_ms = (uint32_t)s_presets[0].default_sec * 1000u;
    s->remaining_ms = s->total_ms;
    s->battery_pct = 85;
    s->audio_on = 1;
}

void mw_session_restore(mw_session_t *s, uint8_t preset_idx, uint16_t custom_sec)
{
    if (preset_idx < MW_PRESET_COUNT) {
        s->preset_idx = preset_idx;
    }
    if (custom_sec >= 1 && custom_sec <= (MW_CUSTOM_MAX_MIN * 60 + 59)) {
        s->custom_sec = custom_sec;
    }
    if (s->screen == MW_SCR_IDLE) {
        uint16_t sec = current_preset_sec(s);
        s->total_ms = (uint32_t)sec * 1000u;
        s->remaining_ms = s->total_ms;
    }
}

void mw_session_sync(mw_session_t *s, uint32_t now_ms)
{
    s->last_tick_ms = now_ms;
}

void mw_session_tick(mw_session_t *s, uint32_t now_ms)
{
    uint32_t dt = now_ms - s->last_tick_ms;
    s->last_tick_ms = now_ms;
    if (dt > 1000u) dt = 1000u; /* guard against stalls */

    s->anim_ms += dt;

    if (s->closing_ms > 0) {
        if (dt >= s->closing_ms) {
            s->closing_ms = 0;
        } else {
            s->closing_ms -= dt;
        }
    }

    if (s->screen == MW_SCR_RUNNING || s->screen == MW_SCR_WARNING) {
        if (dt >= s->remaining_ms) {
            s->remaining_ms = 0;
            s->screen = MW_SCR_FINISHED;
            s->pending_sfx = MW_SFX_WARN;
        } else {
            s->remaining_ms -= dt;
            if (s->screen == MW_SCR_RUNNING &&
                in_warning_zone(s->remaining_ms, s->total_ms)) {
                s->screen = MW_SCR_WARNING;
                s->pending_sfx = MW_SFX_WARN;
            }
        }
    }
}

void mw_session_on_key(mw_session_t *s, mw_key_event_t ev)
{
    if (ev == MW_EV_NONE) return;

    switch (s->screen) {
    case MW_SCR_IDLE:
        if (ev == MW_EV_UP_SHORT) {
            s->preset_idx = (uint8_t)((s->preset_idx + MW_PRESET_COUNT - 1) % MW_PRESET_COUNT);
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->closing_ms = 0;
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_DOWN_SHORT) {
            s->preset_idx = (uint8_t)((s->preset_idx + 1) % MW_PRESET_COUNT);
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->closing_ms = 0;
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_OK_SHORT) {
            if (s->preset_idx == MW_PRESET_CUSTOM_IDX) {
                enter_custom(s);
            } else {
                start_cooking(s, current_preset_sec(s));
            }
        } else if (ev == MW_EV_OK_LONG) {
            enter_custom(s);
        }
        break;

    case MW_SCR_CUSTOM:
        if (ev == MW_EV_UP_SHORT || ev == MW_EV_UP_REPEAT) {
            if (s->edit_field == 0) {
                s->edit_min = (uint8_t)((s->edit_min + 1) % (MW_CUSTOM_MAX_MIN + 1));
            } else {
                s->edit_sec = (uint8_t)((s->edit_sec + 1) % 60);
            }
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_DOWN_SHORT || ev == MW_EV_DOWN_REPEAT) {
            if (s->edit_field == 0) {
                s->edit_min = (uint8_t)((s->edit_min + MW_CUSTOM_MAX_MIN) % (MW_CUSTOM_MAX_MIN + 1));
            } else {
                s->edit_sec = (uint8_t)((s->edit_sec + 59) % 60);
            }
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_OK_SHORT) {
            if (s->edit_field == 0) {
                s->edit_field = 1;
                s->pending_sfx = MW_SFX_TICK;
            } else {
                uint16_t total = (uint16_t)s->edit_min * 60u + (uint16_t)s->edit_sec;
                if (total == 0) {
                    /* Avoid 00:00 start: bump to 10s */
                    s->edit_sec = 10;
                    total = 10;
                }
                s->custom_sec = total;
                s->preset_idx = MW_PRESET_CUSTOM_IDX;
                start_cooking(s, total);
            }
        } else if (ev == MW_EV_OK_LONG) {
            /* Cancel and return to 01 Idle */
            s->screen = MW_SCR_IDLE;
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->pending_sfx = MW_SFX_RESET;
        }
        break;

    case MW_SCR_RUNNING:
        if (ev == MW_EV_UP_SHORT) {
            uint32_t max_ms = (uint32_t)(MW_CUSTOM_MAX_MIN * 60u + 59u) * 1000u;
            s->remaining_ms += 60000u;
            if (s->remaining_ms > max_ms) s->remaining_ms = max_ms;
            if (s->remaining_ms > s->total_ms) s->total_ms = s->remaining_ms;
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_DOWN_SHORT) {
            uint32_t floor_ms = (uint32_t)MW_RUNNING_MIN_SEC * 1000u;
            if (s->remaining_ms > floor_ms + 60000u) {
                s->remaining_ms -= 60000u;
            } else if (s->remaining_ms > floor_ms) {
                s->remaining_ms = floor_ms;
            }
            if (in_warning_zone(s->remaining_ms, s->total_ms)) {
                s->screen = MW_SCR_WARNING;
                s->pending_sfx = MW_SFX_WARN;
            } else {
                s->pending_sfx = MW_SFX_TICK;
            }
        } else if (ev == MW_EV_OK_SHORT) {
            s->screen = MW_SCR_PAUSED;
            s->pending_sfx = MW_SFX_PAUSE;
        } else if (ev == MW_EV_OK_LONG) {
            s->screen = MW_SCR_IDLE;
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->pending_sfx = MW_SFX_RESET;
        }
        break;

    case MW_SCR_WARNING:
        if (ev == MW_EV_UP_SHORT) {
            uint32_t max_ms = (uint32_t)(MW_CUSTOM_MAX_MIN * 60u + 59u) * 1000u;
            s->remaining_ms += 60000u;
            if (s->remaining_ms > max_ms) s->remaining_ms = max_ms;
            if (s->remaining_ms > s->total_ms) s->total_ms = s->remaining_ms;
            if (!in_warning_zone(s->remaining_ms, s->total_ms)) {
                s->screen = MW_SCR_RUNNING;
            }
            s->pending_sfx = MW_SFX_TICK;
        } else if (ev == MW_EV_DOWN_SHORT) {
            /* Disabled in warning state to prevent accidental zero */
        } else if (ev == MW_EV_OK_SHORT) {
            s->screen = MW_SCR_PAUSED;
            s->pending_sfx = MW_SFX_PAUSE;
        } else if (ev == MW_EV_OK_LONG) {
            s->screen = MW_SCR_IDLE;
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->pending_sfx = MW_SFX_RESET;
        }
        break;

    case MW_SCR_PAUSED:
        if (ev == MW_EV_OK_SHORT) {
            s->screen = in_warning_zone(s->remaining_ms, s->total_ms)
                            ? MW_SCR_WARNING
                            : MW_SCR_RUNNING;
            s->pending_sfx = MW_SFX_IGNITE;
        } else if (ev == MW_EV_OK_LONG) {
            s->screen = MW_SCR_IDLE;
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
            s->pending_sfx = MW_SFX_RESET;
        }
        break;

    case MW_SCR_FINISHED:
        /* Any key stops alarm -> play 掀盖散香 closing animation & return to 01 Idle */
        s->screen = MW_SCR_IDLE;
        {
            uint16_t sec = current_preset_sec(s);
            s->total_ms = (uint32_t)sec * 1000u;
            s->remaining_ms = s->total_ms;
        }
        s->closing_ms = MW_FINISH_CLOSE_MS;
        s->pending_sfx = MW_SFX_ALARM_STOP;
        break;
    }
}

void mw_session_view(const mw_session_t *s, mw_view_t *out)
{
    out->screen = s->screen;
    out->preset_idx = s->preset_idx;
    out->dish_name = mw_get_preset(s->preset_idx)->name;
    out->total_ms = s->total_ms;
    out->remaining_ms = s->remaining_ms;
    out->edit_min = s->edit_min;
    out->edit_sec = s->edit_sec;
    out->edit_field = s->edit_field;
    out->anim_ms = s->anim_ms;
    out->closing_ms = s->closing_ms;
    out->battery_pct = s->battery_pct;
    out->audio_on = s->audio_on;
}

mw_sound_t mw_session_take_sfx(mw_session_t *s)
{
    mw_sound_t sfx = s->pending_sfx;
    s->pending_sfx = MW_SFX_NONE;
    return sfx;
}
