#include "yzx_keys.h"

#include "yzx_config.h"

yzx_key_id yzx_key_from_mv(int mv)
{
    if (mv < 0) {
        return YZX_KEY_NONE;
    }
    if (mv < 150) {
        return YZX_KEY_UP;
    }
    if (mv < 447) {
        return YZX_KEY_DOWN;
    }
    if (mv < 1900) {
        return YZX_KEY_OK;
    }
    return YZX_KEY_NONE;
}

void yzx_keys_init(yzx_keys_t *keys)
{
    keys->synced = 0;
    keys->stable = YZX_KEY_NONE;
    keys->candidate = YZX_KEY_NONE;
    keys->candidate_since = 0;
    keys->pressed_since = 0;
    keys->repeat_since = 0;
    keys->long_sent = 0;
}

static int push(yzx_key_event_t *out, int n, int max_out, yzx_key_id key, yzx_key_kind kind)
{
    if (n < max_out && out) {
        out[n].key = key;
        out[n].kind = kind;
    }
    return n + 1;
}

int yzx_keys_sample(yzx_keys_t *keys, int mv, uint32_t now_ms,
                    yzx_key_event_t *out, int max_out)
{
    yzx_key_id id = yzx_key_from_mv(mv);
    int n = 0;

    if (!keys->synced) {
        keys->synced = 1;
        keys->candidate = id;
        keys->candidate_since = now_ms;
        return 0;
    }

    if (id != keys->candidate) {
        keys->candidate = id;
        keys->candidate_since = now_ms;
    }
    uint32_t cand_age = now_ms - keys->candidate_since;

    if (keys->stable == YZX_KEY_NONE) {
        if (keys->candidate != YZX_KEY_NONE && cand_age >= YZX_KEY_CONFIRM_MS) {
            keys->stable = keys->candidate;
            keys->pressed_since = now_ms;
            keys->long_sent = 0;
        }
        return 0;
    }

    if (keys->candidate != keys->stable) {
        if (cand_age >= YZX_KEY_HOLD_MS) {
            if (!keys->long_sent) {
                n = push(out, n, max_out, keys->stable, YZX_EV_CLICK);
            }
            if (keys->candidate == YZX_KEY_NONE) {
                keys->stable = YZX_KEY_NONE;
            } else {
                keys->stable = keys->candidate;
                keys->pressed_since = now_ms;
                keys->long_sent = 0;
            }
        }
        return n;
    }

    uint32_t held = now_ms - keys->pressed_since;
    if (!keys->long_sent && held >= YZX_KEY_LONG_MS) {
        n = push(out, n, max_out, keys->stable, YZX_EV_LONG);
        keys->long_sent = 1;
        keys->repeat_since = now_ms;
    } else if (keys->long_sent &&
               (keys->stable == YZX_KEY_UP || keys->stable == YZX_KEY_DOWN) &&
               (now_ms - keys->repeat_since) >= YZX_KEY_REPEAT_MS) {
        n = push(out, n, max_out, keys->stable, YZX_EV_REPEAT);
        keys->repeat_since = now_ms;
    }
    return n;
}
