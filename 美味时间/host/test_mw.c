#include "mw_config.h"
#include "mw_keys.h"
#include "mw_session.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_keys(void)
{
    mw_keys_t k;
    mw_keys_init(&k);
    mw_key_event_t ev[4];

    /* Voltage windows */
    assert(mw_keys_decode_mv(-1) == MW_RAW_NONE);
    assert(mw_keys_decode_mv(0) == MW_RAW_UP);
    assert(mw_keys_decode_mv(149) == MW_RAW_UP);
    assert(mw_keys_decode_mv(150) == MW_RAW_DOWN);
    assert(mw_keys_decode_mv(446) == MW_RAW_DOWN);
    assert(mw_keys_decode_mv(447) == MW_RAW_OK);
    assert(mw_keys_decode_mv(1899) == MW_RAW_OK);
    assert(mw_keys_decode_mv(1900) == MW_RAW_NONE);

    /* Short OK press */
    assert(mw_keys_sample(&k, 600, 0, ev, 4) == 0);
    assert(mw_keys_sample(&k, 600, 40, ev, 4) == 0); /* debounced pressed */
    assert(mw_keys_sample(&k, 3300, 120, ev, 4) == 0);
    assert(mw_keys_sample(&k, 3300, 160, ev, 4) == 1);
    assert(ev[0] == MW_EV_OK_SHORT);

    /* Long OK press (1.0s) should fire once and NOT emit short on release */
    assert(mw_keys_sample(&k, 600, 200, ev, 4) == 0);
    assert(mw_keys_sample(&k, 600, 240, ev, 4) == 0);
    assert(mw_keys_sample(&k, 600, 1239, ev, 4) == 0);
    assert(mw_keys_sample(&k, 600, 1240, ev, 4) == 1);
    assert(ev[0] == MW_EV_OK_LONG);
    assert(mw_keys_sample(&k, 3300, 1300, ev, 4) == 0);
    assert(mw_keys_sample(&k, 3300, 1350, ev, 4) == 0);

    /* Hold repeat on UP */
    assert(mw_keys_sample(&k, 10, 2000, ev, 4) == 0);
    assert(mw_keys_sample(&k, 10, 2040, ev, 4) == 0);
    assert(mw_keys_sample(&k, 10, 2460, ev, 4) == 1);
    assert(ev[0] == MW_EV_UP_REPEAT);
    assert(mw_keys_sample(&k, 10, 2570, ev, 4) == 1);
    assert(ev[0] == MW_EV_UP_REPEAT);
    assert(mw_keys_sample(&k, 3300, 2600, ev, 4) == 0);
    assert(mw_keys_sample(&k, 3300, 2650, ev, 4) == 0);
}

static void test_state_machine(void)
{
    mw_session_t s;
    mw_session_init(&s);
    mw_session_sync(&s, 0);

    /* 01 Idle preset wrap */
    assert(s.screen == MW_SCR_IDLE);
    assert(s.preset_idx == 0);
    assert(strcmp(mw_get_preset(0)->name, "溏心蛋") == 0);
    assert(s.total_ms == 360000u);

    mw_session_on_key(&s, MW_EV_UP_SHORT);
    assert(s.preset_idx == 4); /* wraps to 自定义 */
    mw_session_on_key(&s, MW_EV_DOWN_SHORT);
    assert(s.preset_idx == 0);

    /* 01 -> 02 Custom via OK long */
    mw_session_on_key(&s, MW_EV_OK_LONG);
    assert(s.screen == MW_SCR_CUSTOM);
    assert(s.edit_min == 6 && s.edit_sec == 0 && s.edit_field == 0);
    mw_session_on_key(&s, MW_EV_UP_SHORT);
    assert(s.edit_min == 7);
    mw_session_on_key(&s, MW_EV_OK_SHORT); /* switch to seconds */
    assert(s.edit_field == 1);
    mw_session_on_key(&s, MW_EV_UP_REPEAT);
    assert(s.edit_sec == 1);
    mw_session_on_key(&s, MW_EV_OK_LONG); /* cancel back to 01 */
    assert(s.screen == MW_SCR_IDLE);

    /* 01 -> 03 Running */
    mw_session_on_key(&s, MW_EV_OK_SHORT);
    assert(s.screen == MW_SCR_RUNNING);
    assert(s.remaining_ms == 360000u);

    /* Running UP +1min / DOWN -1min */
    mw_session_on_key(&s, MW_EV_UP_SHORT);
    assert(s.remaining_ms == 420000u);
    mw_session_on_key(&s, MW_EV_DOWN_SHORT);
    assert(s.remaining_ms == 360000u);

    /* Running -> 05 Paused -> Running */
    mw_session_on_key(&s, MW_EV_OK_SHORT);
    assert(s.screen == MW_SCR_PAUSED);
    mw_session_tick(&s, 500);
    assert(s.remaining_ms == 360000u); /* frozen while paused */
    mw_session_on_key(&s, MW_EV_UP_SHORT); /* ignored while paused */
    assert(s.remaining_ms == 360000u);
    mw_session_on_key(&s, MW_EV_OK_SHORT);
    assert(s.screen == MW_SCR_RUNNING);

    /* Advance into 04 Warning (<10% of 420s = 42s) */
    uint32_t t = 500;
    for (int i = 0; i < 325; i++) {
        t += 1000;
        mw_session_tick(&s, t);
    }
    assert(s.screen == MW_SCR_WARNING);
    uint32_t rem_before_down = s.remaining_ms;
    mw_session_on_key(&s, MW_EV_DOWN_SHORT); /* disabled in warning */
    assert(s.remaining_ms == rem_before_down);

    /* Advance to 06 Finished */
    for (int i = 0; i < 40; i++) {
        t += 1000;
        mw_session_tick(&s, t);
    }
    assert(s.screen == MW_SCR_FINISHED);
    assert(s.remaining_ms == 0);

    /* Any key on 06 -> 01 Idle with closing animation */
    mw_session_on_key(&s, MW_EV_DOWN_SHORT);
    assert(s.screen == MW_SCR_IDLE);
    assert(s.closing_ms == MW_FINISH_CLOSE_MS);
}

int main(void)
{
    test_keys();
    test_state_machine();
    printf("All mw_keys & mw_session unit tests PASSED.\n");
    return 0;
}
