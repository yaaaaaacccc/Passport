#include "yzx_session.h"

#include "yzx_config.h"

#include <string.h>

static const uint8_t k_presets[YZX_PRESET_COUNT] = {15, 25, 30, 45, 60};

static void commit_minutes(yzx_session_t *s, uint8_t minutes)
{
    s->minutes = minutes;
    s->duration_ms = (uint32_t)minutes * 60u * 1000u;
}

static void note_flash(yzx_session_t *s)
{
    s->flash_ms = YZX_BOUND_FLASH_MS;
}

static int preset_index(uint8_t minutes)
{
    for (int i = 0; i < YZX_PRESET_COUNT; i++) {
        if (k_presets[i] == minutes) {
            return i;
        }
    }
    return -1;
}

static void cycle_preset(yzx_session_t *s, int dir)
{
    int idx = preset_index(s->minutes);
    if (idx >= 0) {
        idx = (idx + dir + YZX_PRESET_COUNT) % YZX_PRESET_COUNT;
        commit_minutes(s, k_presets[idx]);
        return;
    }
    if (dir > 0) {
        for (int i = 0; i < YZX_PRESET_COUNT; i++) {
            if (k_presets[i] > s->minutes) {
                commit_minutes(s, k_presets[i]);
                return;
            }
        }
        commit_minutes(s, k_presets[0]);
        return;
    }
    for (int i = YZX_PRESET_COUNT - 1; i >= 0; i--) {
        if (k_presets[i] < s->minutes) {
            commit_minutes(s, k_presets[i]);
            return;
        }
    }
    commit_minutes(s, k_presets[YZX_PRESET_COUNT - 1]);
}

static void step_minutes(yzx_session_t *s, int delta)
{
    int next = (int)s->minutes + delta;
    if (next < YZX_MIN_MINUTES || next > YZX_MAX_MINUTES) {
        note_flash(s);
        if (next < YZX_MIN_MINUTES) {
            next = YZX_MIN_MINUTES;
        }
        if (next > YZX_MAX_MINUTES) {
            next = YZX_MAX_MINUTES;
        }
    }
    s->minutes = (uint8_t)next;
}

static void extinguish(yzx_session_t *s)
{
    s->phase = YZX_COLD;
    s->active_ms = 0;
    s->anim_ms = 0;
    s->ignite_ms = 0;
    s->fade_ms = 0;
    commit_minutes(s, s->minutes);
}

static void begin_ignite(yzx_session_t *s)
{
    commit_minutes(s, s->minutes);
    s->phase = YZX_IGNITING;
    s->active_ms = 0;
    s->anim_ms = 0;
    s->ignite_ms = 0;
    s->fade_ms = 0;
}

static void begin_relight(yzx_session_t *s)
{
    s->phase = YZX_RELIGHT;
    s->ignite_ms = 0;
    s->fade_ms = 0;
}

static void apply_burn(yzx_session_t *s, uint32_t dt)
{
    if (dt == 0 || s->phase != YZX_BURNING) {
        return;
    }
    uint32_t room = s->duration_ms - s->active_ms;
    uint32_t step = dt < room ? dt : room;
    s->active_ms += step;
    s->anim_ms += step;
    if (s->active_ms >= s->duration_ms) {
        s->phase = YZX_BURNED;
        s->completions += 1u;
        s->fade_ms = 0;
    }
}

static void fade_clock(uint32_t *acc, uint32_t dt, uint32_t limit)
{
    if (*acc >= limit) {
        return;
    }
    uint32_t room = limit - *acc;
    *acc += dt < room ? dt : room;
}

void yzx_session_init(yzx_session_t *s)
{
    memset(s, 0, sizeof(*s));
    s->phase = YZX_COLD;
    commit_minutes(s, YZX_DEFAULT_MINUTES);
}

void yzx_session_set_minutes(yzx_session_t *s, uint8_t minutes)
{
    if (minutes < YZX_MIN_MINUTES || minutes > YZX_MAX_MINUTES ||
        (minutes % YZX_STEP_MINUTES) != 0) {
        return;
    }
    if (s->phase == YZX_BURNING || s->phase == YZX_PAUSED || s->phase == YZX_RELIGHT ||
        s->phase == YZX_IGNITING) {
        return;
    }
    commit_minutes(s, minutes);
}

void yzx_session_sync(yzx_session_t *s, uint32_t now_ms)
{
    s->last_ms = now_ms;
    s->synced = 1;
}

void yzx_session_tick(yzx_session_t *s, uint32_t now_ms)
{
    if (!s->synced) {
        yzx_session_sync(s, now_ms);
        return;
    }
    uint32_t dt = now_ms - s->last_ms;
    s->last_ms = now_ms;
    if (s->flash_ms > 0) {
        s->flash_ms = dt >= s->flash_ms ? 0 : s->flash_ms - dt;
    }
    if (dt == 0) {
        return;
    }

    if (s->phase == YZX_IGNITING || s->phase == YZX_RELIGHT) {
        uint32_t limit = s->phase == YZX_IGNITING ? YZX_IGNITE_MS : YZX_RELIGHT_MS;
        uint32_t into = s->ignite_ms + dt;
        if (into < limit) {
            s->ignite_ms = into;
            s->anim_ms += dt;
            return;
        }
        uint32_t burn_dt = into - limit;
        s->anim_ms += dt - burn_dt;
        s->ignite_ms = limit;
        s->phase = YZX_BURNING;
        apply_burn(s, burn_dt);
        return;
    }
    if (s->phase == YZX_BURNING) {
        apply_burn(s, dt);
        return;
    }
    if (s->phase == YZX_PAUSED) {
        fade_clock(&s->fade_ms, dt, YZX_PAUSE_FADE_MS);
        return;
    }
    if (s->phase == YZX_BURNED) {
        fade_clock(&s->fade_ms, dt, YZX_BURNOUT_SMOKE_MS);
    }
}

void yzx_session_on_key(yzx_session_t *s, yzx_key_event_t ev)
{
    int directional = ev.kind == YZX_EV_CLICK || ev.kind == YZX_EV_LONG || ev.kind == YZX_EV_REPEAT;

    if (ev.kind == YZX_EV_LONG && ev.key == YZX_KEY_OK) {
        if (s->phase == YZX_BURNING || s->phase == YZX_PAUSED || s->phase == YZX_IGNITING ||
            s->phase == YZX_RELIGHT) {
            extinguish(s);
        } else if (s->phase == YZX_SETTING) {
            commit_minutes(s, s->minutes);
            s->phase = YZX_COLD;
            s->active_ms = 0;
        } else if (s->phase == YZX_BURNED) {
            extinguish(s);
        }
        return;
    }

    if (s->phase == YZX_COLD && directional && (ev.key == YZX_KEY_UP || ev.key == YZX_KEY_DOWN)) {
        cycle_preset(s, ev.key == YZX_KEY_UP ? 1 : -1);
        return;
    }
    if (s->phase == YZX_SETTING && directional && (ev.key == YZX_KEY_UP || ev.key == YZX_KEY_DOWN)) {
        step_minutes(s, ev.key == YZX_KEY_UP ? YZX_STEP_MINUTES : -YZX_STEP_MINUTES);
        return;
    }
    if (ev.kind != YZX_EV_CLICK) {
        return;
    }

    switch (s->phase) {
    case YZX_COLD:
        if (ev.key == YZX_KEY_OK) {
            s->phase = YZX_SETTING;
        }
        break;
    case YZX_SETTING:
        if (ev.key == YZX_KEY_OK) {
            begin_ignite(s);
        }
        break;
    case YZX_IGNITING:
    case YZX_RELIGHT:
        break;
    case YZX_BURNING:
        if (ev.key == YZX_KEY_OK) {
            s->phase = YZX_PAUSED;
            s->fade_ms = 0;
        }
        break;
    case YZX_PAUSED:
        if (ev.key == YZX_KEY_OK) {
            begin_relight(s);
        }
        break;
    case YZX_BURNED:
        if (ev.key == YZX_KEY_OK) {
            begin_ignite(s);
        } else if (ev.key == YZX_KEY_DOWN) {
            s->phase = YZX_SETTING;
        }
        break;
    }
}

void yzx_session_view(const yzx_session_t *s, yzx_view_t *v)
{
    v->phase = s->phase;
    v->minutes = s->minutes;
    v->anim_ms = s->anim_ms;
    v->ignite_ms = s->ignite_ms;
    v->fade_ms = s->fade_ms;
    v->flash_ms = s->flash_ms;
    v->completions = s->completions;
    if (s->phase == YZX_COLD || s->phase == YZX_SETTING || s->phase == YZX_IGNITING) {
        v->duration_ms = (uint32_t)s->minutes * 60u * 1000u;
        v->remaining_ms = v->duration_ms;
    } else if (s->phase == YZX_BURNED) {
        v->duration_ms = s->duration_ms;
        v->remaining_ms = 0;
    } else {
        v->duration_ms = s->duration_ms;
        v->remaining_ms = s->duration_ms - s->active_ms;
    }
}

const char *yzx_phase_name(yzx_phase_t phase)
{
    switch (phase) {
    case YZX_COLD: return "cold";
    case YZX_SETTING: return "setting";
    case YZX_IGNITING: return "igniting";
    case YZX_RELIGHT: return "relight";
    case YZX_BURNING: return "burning";
    case YZX_PAUSED: return "paused";
    case YZX_BURNED: return "burned";
    }
    return "unknown";
}

void yzx_format_clock(uint32_t remaining_ms, char out[6])
{
    uint32_t sec = (remaining_ms + 999u) / 1000u;
    uint32_t minutes = sec / 60u;
    uint32_t seconds = sec % 60u;
    if (minutes > 99u) {
        minutes = 99u;
    }
    out[0] = (char)('0' + (minutes / 10u));
    out[1] = (char)('0' + (minutes % 10u));
    out[2] = ':';
    out[3] = (char)('0' + (seconds / 10u));
    out[4] = (char)('0' + (seconds % 10u));
    out[5] = '\0';
}

void yzx_format_minutes(uint8_t minutes, char out[16])
{
    char tmp[4];
    int n = 0;
    if (minutes >= 100) {
        minutes = 99;
    }
    if (minutes >= 10) {
        tmp[n++] = (char)('0' + minutes / 10);
    }
    tmp[n++] = (char)('0' + minutes % 10);
    tmp[n] = '\0';
    memcpy(out, tmp, (size_t)n);
    memcpy(out + n, " 分钟", sizeof(" 分钟"));
}
