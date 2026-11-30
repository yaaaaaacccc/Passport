#include "yzx_bg_asset.h"
#include "yzx_color.h"
#include "yzx_config.h"
#include "yzx_draw.h"
#include "yzx_font.h"
#include "yzx_geom.h"
#include "yzx_keys.h"
#include "yzx_session.h"
#include "yzx_sin.h"
#include "yzx_strings.h"

#include <stdio.h>
#include <string.h>

static int g_fail;

static void expect(int cond, const char *file, int line, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s:%d %s\n", file, line, msg);
        g_fail++;
    }
}

#define EXPECT(cond) expect((cond), __FILE__, __LINE__, #cond)

static void click(yzx_session_t *s, yzx_key_id key)
{
    yzx_key_event_t ev = {key, YZX_EV_CLICK};
    yzx_session_on_key(s, ev);
}

static void hold(yzx_session_t *s, yzx_key_id key, yzx_key_kind kind)
{
    yzx_key_event_t ev = {key, kind};
    yzx_session_on_key(s, ev);
}

static uint32_t duration_of(uint8_t minutes)
{
    return (uint32_t)minutes * 60u * 1000u;
}

static void light(yzx_session_t *s)
{
    click(s, YZX_KEY_OK);
    click(s, YZX_KEY_OK);
}

static void test_presets_and_steps(void)
{
    yzx_session_t s;
    yzx_view_t v;
    yzx_session_init(&s);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_COLD);
    EXPECT(v.minutes == 25);

    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 30);
    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 45);
    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 60);
    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 15);
    click(&s, YZX_KEY_DOWN);
    EXPECT(s.minutes == 60);
    yzx_session_init(&s);
    click(&s, YZX_KEY_DOWN);
    EXPECT(s.minutes == 15);
    click(&s, YZX_KEY_DOWN);
    EXPECT(s.minutes == 60);

    yzx_session_init(&s);
    click(&s, YZX_KEY_OK);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_SETTING);
    click(&s, YZX_KEY_UP);
    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 35);
    EXPECT(s.minutes != 15 && s.minutes != 25 && s.minutes != 30 && s.minutes != 45 &&
           s.minutes != 60);
    hold(&s, YZX_KEY_OK, YZX_EV_LONG);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_COLD);
    EXPECT(v.minutes == 35);
    click(&s, YZX_KEY_UP);
    EXPECT(s.minutes == 45);

    yzx_session_init(&s);
    click(&s, YZX_KEY_OK);
    for (int i = 0; i < 30; i++) {
        click(&s, YZX_KEY_UP);
    }
    EXPECT(s.minutes == 90);
    EXPECT(s.flash_ms == YZX_BOUND_FLASH_MS);
    for (int i = 0; i < 40; i++) {
        click(&s, YZX_KEY_DOWN);
    }
    EXPECT(s.minutes == 5);

    char label[16];
    yzx_format_minutes(25, label);
    EXPECT(strcmp(label, "25 分钟") == 0);
    yzx_format_minutes(5, label);
    EXPECT(strcmp(label, "5 分钟") == 0);
    char clock[6];
    yzx_format_clock((12u * 60u + 36u) * 1000u, clock);
    EXPECT(strcmp(clock, "12:36") == 0);
    yzx_format_clock(1, clock);
    EXPECT(strcmp(clock, "00:01") == 0);
    yzx_format_clock(0, clock);
    EXPECT(strcmp(clock, "00:00") == 0);
}

static void test_burn_pause_relight_wrap(void)
{
    yzx_session_t s;
    yzx_view_t v;
    yzx_session_init(&s);
    yzx_session_sync(&s, 0);
    light(&s);
    yzx_session_tick(&s, 400);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_IGNITING);
    EXPECT(yzx_tip_y(v.remaining_ms, v.duration_ms) == YZX_TIP_Y_FULL);
    click(&s, YZX_KEY_OK);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_IGNITING);

    hold(&s, YZX_KEY_OK, YZX_EV_LONG);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_COLD);
    EXPECT(v.completions == 0);

    yzx_session_init(&s);
    yzx_session_sync(&s, 0);
    light(&s);
    yzx_session_tick(&s, YZX_IGNITE_MS);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_BURNING);
    yzx_session_tick(&s, YZX_IGNITE_MS + 10000);
    yzx_session_view(&s, &v);
    uint32_t frozen = v.remaining_ms;
    int tip = yzx_tip_y(v.remaining_ms, v.duration_ms);
    EXPECT(tip > YZX_TIP_Y_FULL);
    click(&s, YZX_KEY_OK);
    yzx_session_tick(&s, YZX_IGNITE_MS + 10000 + 60000);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_PAUSED);
    EXPECT(v.remaining_ms == frozen);
    EXPECT(yzx_tip_y(v.remaining_ms, v.duration_ms) == tip);
    EXPECT(v.fade_ms == YZX_PAUSE_FADE_MS);
    EXPECT(yzx_smoke_strength(&v) == 0);
    EXPECT(yzx_ember_strength(&v) == 0);

    click(&s, YZX_KEY_OK);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_RELIGHT);
    EXPECT(v.remaining_ms == frozen);
    EXPECT(yzx_tip_y(v.remaining_ms, v.duration_ms) == tip);
    EXPECT(yzx_ember_strength(&v) == 0);
    yzx_session_tick(&s, YZX_IGNITE_MS + 10000 + 60000 + YZX_RELIGHT_MS);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_BURNING);
    EXPECT(v.remaining_ms == frozen);
    yzx_session_tick(&s, YZX_IGNITE_MS + 10000 + 60000 + YZX_RELIGHT_MS + 2500);
    yzx_session_view(&s, &v);
    EXPECT(v.remaining_ms == frozen - 2500u);
    EXPECT(yzx_tip_y(v.remaining_ms, v.duration_ms) >= tip);

    hold(&s, YZX_KEY_OK, YZX_EV_LONG);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_COLD);
    EXPECT(v.completions == 0);
    EXPECT(yzx_tip_y(v.remaining_ms, v.duration_ms) == YZX_TIP_Y_FULL);

    yzx_session_init(&s);
    yzx_session_sync(&s, 0);
    light(&s);
    yzx_session_tick(&s, YZX_IGNITE_MS + duration_of(25));
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_BURNED);
    EXPECT(v.completions == 1);
    click(&s, YZX_KEY_UP);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_BURNED);
    click(&s, YZX_KEY_DOWN);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_SETTING);
    hold(&s, YZX_KEY_OK, YZX_EV_LONG);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_COLD);

    yzx_session_init(&s);
    yzx_session_sync(&s, 0);
    light(&s);
    yzx_session_tick(&s, YZX_IGNITE_MS + duration_of(25));
    click(&s, YZX_KEY_OK);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_IGNITING);
    EXPECT(v.completions == 1);

    uint32_t t0 = 0xFFFFF000u;
    yzx_session_init(&s);
    yzx_session_sync(&s, t0);
    light(&s);
    uint32_t t1 = t0 + YZX_IGNITE_MS;
    yzx_session_tick(&s, t1);
    uint32_t t2 = 0x10u;
    yzx_session_tick(&s, t2);
    uint32_t burn_dt = t2 - t1;
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_BURNING);
    EXPECT(v.remaining_ms == duration_of(25) - burn_dt);
    click(&s, YZX_KEY_OK);
    uint32_t rem = duration_of(25) - burn_dt;
    uint32_t t3 = t2 + 0x100u;
    yzx_session_tick(&s, t3);
    yzx_session_view(&s, &v);
    EXPECT(v.phase == YZX_PAUSED);
    EXPECT(v.remaining_ms == rem);
}

static void test_keys(void)
{
    EXPECT(yzx_key_from_mv(0) == YZX_KEY_UP);
    EXPECT(yzx_key_from_mv(149) == YZX_KEY_UP);
    EXPECT(yzx_key_from_mv(150) == YZX_KEY_DOWN);
    EXPECT(yzx_key_from_mv(446) == YZX_KEY_DOWN);
    EXPECT(yzx_key_from_mv(447) == YZX_KEY_OK);
    EXPECT(yzx_key_from_mv(1899) == YZX_KEY_OK);
    EXPECT(yzx_key_from_mv(1900) == YZX_KEY_NONE);
    EXPECT(yzx_key_from_mv(3300) == YZX_KEY_NONE);
    EXPECT(yzx_key_from_mv(-1) == YZX_KEY_NONE);

    yzx_keys_t keys;
    yzx_key_event_t ev[4];
    yzx_keys_init(&keys);
    EXPECT(yzx_keys_sample(&keys, 0, 0, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 0, 40, ev, 4) == 0);
    EXPECT(keys.stable == YZX_KEY_UP);
    EXPECT(yzx_keys_sample(&keys, 0, 40 + YZX_KEY_LONG_MS - 1, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 0, 40 + YZX_KEY_LONG_MS, ev, 4) == 1);
    EXPECT(ev[0].kind == YZX_EV_LONG);
    EXPECT(yzx_keys_sample(&keys, 3300, 40 + YZX_KEY_LONG_MS + YZX_KEY_HOLD_MS, ev, 4) == 0);

    yzx_keys_init(&keys);
    EXPECT(yzx_keys_sample(&keys, 595, 0, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 595, 40, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 3300, 100, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 3300, 100 + 120, ev, 4) == 1);
    EXPECT(ev[0].key == YZX_KEY_OK && ev[0].kind == YZX_EV_CLICK);

    yzx_keys_init(&keys);
    EXPECT(yzx_keys_sample(&keys, 0, 0, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 0, 20, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 3300, 30, ev, 4) == 0);
    EXPECT(yzx_keys_sample(&keys, 3300, 200, ev, 4) == 0);
    EXPECT(keys.stable == YZX_KEY_NONE);
}

static void test_geometry_and_pixels(void)
{
    uint32_t duration = duration_of(25);
    uint32_t remain = (12u * 60u + 36u) * 1000u;
    EXPECT(yzx_tip_y(duration, duration) == YZX_TIP_Y_FULL);
    EXPECT(yzx_tip_y(remain, duration) == YZX_TIP_Y_MID);
    EXPECT(yzx_tip_y(0, duration) == YZX_STICK_BASE_Y);
    EXPECT(yzx_tip_y(0, duration) != YZX_DOC_TIP_Y_BURNED);
    int prev = yzx_tip_y(duration, duration);
    for (uint32_t left = duration; left > 0; left -= 1000u) {
        int y = yzx_tip_y(left, duration);
        EXPECT(y >= prev);
        EXPECT(y <= YZX_STICK_BASE_Y);
        prev = y;
    }

    uint16_t paper = yzx_bg_desk[8 * YZX_SCREEN_W + 8];
    EXPECT(yzx_bg_desk[YZX_TIP_Y_FULL * YZX_SCREEN_W + YZX_CX] !=
           yzx_pack565(YZX_STICK_R, YZX_STICK_G, YZX_STICK_B));
    EXPECT(yzx_bg_desk[YZX_TIP_Y_FULL * YZX_SCREEN_W + YZX_CX] ==
               yzx_bg_desk[YZX_TIP_Y_FULL * YZX_SCREEN_W + YZX_CX - 12] ||
           yzx_bg_desk[96 * YZX_SCREEN_W + 120] != paper);
    uint8_t r, g, b;
    yzx_unpack565(yzx_bg_burned[233 * YZX_SCREEN_W + YZX_CX], &r, &g, &b);
    EXPECT(r > b && r > 80);
    yzx_unpack565(yzx_bg_desk[252 * YZX_SCREEN_W + YZX_CX], &r, &g, &b);
    EXPECT(g > r && g > b);

    EXPECT(yzx_font_has_utf8(&yzx_font_title, YZX_COPY_TITLE));
    EXPECT(yzx_font_has_utf8(&yzx_font_title, YZX_COPY_BURNED_TITLE));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_SET_HINT));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_IGNITE_HINT));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_PAUSE_STATUS));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_PAUSE_HINT));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_BURNED_HINT));
    EXPECT(yzx_font_has_utf8(&yzx_font_body, YZX_COPY_MINUS));
    EXPECT(yzx_font_has_utf8(&yzx_font_duration, "25 分钟"));
    EXPECT(yzx_font_has_utf8(&yzx_font_time, "12:36"));
    EXPECT(yzx_sin256(64) == 256);
    EXPECT(yzx_sin256(192) == -256);
}

int main(void)
{
    test_presets_and_steps();
    test_burn_pause_relight_wrap();
    test_keys();
    test_geometry_and_pixels();
    if (g_fail) {
        fprintf(stderr, "%d failed\n", g_fail);
        return 1;
    }
    printf("ok\n");
    return 0;
}
