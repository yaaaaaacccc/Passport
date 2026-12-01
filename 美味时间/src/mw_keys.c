#include "mw_keys.h"
#include "mw_config.h"

#include <string.h>

void mw_keys_init(mw_keys_t *k)
{
    memset(k, 0, sizeof(*k));
}

mw_raw_key_t mw_keys_decode_mv(int mv)
{
    if (mv < 0) return MW_RAW_NONE;
    if (mv < MW_KEY_UP_MAX_MV) return MW_RAW_UP;
    if (mv < MW_KEY_DOWN_MAX_MV) return MW_RAW_DOWN;
    if (mv < MW_KEY_OK_MAX_MV) return MW_RAW_OK;
    return MW_RAW_NONE;
}

static void push_ev(mw_key_event_t *out, int *cnt, int max_out, mw_key_event_t ev)
{
    if (ev != MW_EV_NONE && *cnt < max_out) {
        out[(*cnt)++] = ev;
    }
}

int mw_keys_sample(mw_keys_t *k, int mv, uint32_t now_ms,
                   mw_key_event_t *out, int max_out)
{
    int cnt = 0;
    mw_raw_key_t raw = mw_keys_decode_mv(mv);

    if (raw != k->cand) {
        k->cand = raw;
        k->cand_since = now_ms;
    }

    /* Commit debounced key transition */
    if (k->cand != k->active && (uint32_t)(now_ms - k->cand_since) >= MW_KEY_DEBOUNCE_MS) {
        mw_raw_key_t prev = k->active;
        k->active = k->cand;

        if (prev != MW_RAW_NONE && k->active == MW_RAW_NONE) {
            /* Released */
            if (!k->long_fired && !k->repeat_fired) {
                if (prev == MW_RAW_UP) push_ev(out, &cnt, max_out, MW_EV_UP_SHORT);
                else if (prev == MW_RAW_DOWN) push_ev(out, &cnt, max_out, MW_EV_DOWN_SHORT);
                else if (prev == MW_RAW_OK) push_ev(out, &cnt, max_out, MW_EV_OK_SHORT);
            }
            k->long_fired = 0;
            k->repeat_fired = 0;
        } else if (k->active != MW_RAW_NONE) {
            /* Newly pressed (or switched) */
            k->press_ms = now_ms;
            k->long_fired = 0;
            k->repeat_fired = 0;
            k->next_repeat_ms = now_ms + MW_KEY_REPEAT_DELAY;
        }
    }

    /* Hold behavior while key remains active */
    if (k->active == MW_RAW_OK) {
        if (!k->long_fired && (uint32_t)(now_ms - k->press_ms) >= MW_KEY_LONG_MS) {
            k->long_fired = 1;
            push_ev(out, &cnt, max_out, MW_EV_OK_LONG);
        }
    } else if (k->active == MW_RAW_UP || k->active == MW_RAW_DOWN) {
        if ((int32_t)(now_ms - k->next_repeat_ms) >= 0) {
            k->repeat_fired = 1;
            k->next_repeat_ms = now_ms + MW_KEY_REPEAT_RATE;
            push_ev(out, &cnt, max_out,
                    k->active == MW_RAW_UP ? MW_EV_UP_REPEAT : MW_EV_DOWN_REPEAT);
        }
    }

    return cnt;
}
