#include "yzx_draw.h"

#include "yzx_color.h"
#include "yzx_config.h"
#include "yzx_font.h"
#include "yzx_geom.h"
#include "yzx_sin.h"
#include "yzx_strings.h"

void yzx_blend(yzx_surf_t *s, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    if (a == 0 || x < 0 || x >= s->w || y < s->y0 || y >= s->y0 + s->h) {
        return;
    }
    uint16_t *p = s->px + (y - s->y0) * s->stride + x;
    if (a == 255) {
        *p = yzx_pack565(r, g, b);
        return;
    }
    uint8_t dr, dg, db;
    yzx_unpack565(*p, &dr, &dg, &db);
    uint8_t or_ = (uint8_t)((r * a + dr * (255 - a) + 127) / 255);
    uint8_t og = (uint8_t)((g * a + dg * (255 - a) + 127) / 255);
    uint8_t ob = (uint8_t)((b * a + db * (255 - a) + 127) / 255);
    *p = yzx_pack565(or_, og, ob);
}

void yzx_ember_rgb(uint32_t anim_ms, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint32_t period = YZX_EMBER_PERIOD_MS == 0 ? 1u : YZX_EMBER_PERIOD_MS;
    int phase = (int)((anim_ms % period) * 256u / period);
    int hot = 205 + (yzx_sin256(phase) + 256) * 51 / 512;
    *r = (uint8_t)(YZX_EMBER_R0 + (YZX_EMBER_R1 - YZX_EMBER_R0) * hot / 256);
    *g = (uint8_t)(YZX_EMBER_G0 + (YZX_EMBER_G1 - YZX_EMBER_G0) * hot / 256);
    *b = (uint8_t)(YZX_EMBER_B0 + (YZX_EMBER_B1 - YZX_EMBER_B0) * hot / 256);
}

uint8_t yzx_smoke_strength(const yzx_view_t *view)
{
    if (view->phase == YZX_BURNING) {
        return 255;
    }
    if (view->phase == YZX_IGNITING) {
        if (view->ignite_ms <= YZX_IGNITE_SMOKE_DELAY_MS) {
            return 0;
        }
        uint32_t span = YZX_IGNITE_MS - YZX_IGNITE_SMOKE_DELAY_MS;
        return (uint8_t)((view->ignite_ms - YZX_IGNITE_SMOKE_DELAY_MS) * 255u / span);
    }
    if (view->phase == YZX_RELIGHT) {
        if (view->ignite_ms <= 80u) {
            return 0;
        }
        return (uint8_t)((view->ignite_ms - 80u) * 255u / (YZX_RELIGHT_MS - 80u));
    }
    if (view->phase == YZX_PAUSED) {
        if (view->fade_ms >= YZX_PAUSE_FADE_MS) {
            return 0;
        }
        return (uint8_t)(255u - view->fade_ms * 255u / YZX_PAUSE_FADE_MS);
    }
    if (view->phase == YZX_BURNED) {
        if (view->fade_ms >= YZX_BURNOUT_SMOKE_MS) {
            return 0;
        }
        return (uint8_t)(180u - view->fade_ms * 180u / YZX_BURNOUT_SMOKE_MS);
    }
    return 0;
}

uint8_t yzx_ember_strength(const yzx_view_t *view)
{
    if (view->phase == YZX_BURNING) {
        return 255;
    }
    if (view->phase == YZX_IGNITING) {
        return (uint8_t)(view->ignite_ms * 255u / YZX_IGNITE_MS);
    }
    if (view->phase == YZX_RELIGHT) {
        return (uint8_t)(view->ignite_ms * 255u / YZX_RELIGHT_MS);
    }
    if (view->phase == YZX_PAUSED) {
        if (view->fade_ms >= YZX_PAUSE_FADE_MS) {
            return 0;
        }
        return (uint8_t)(255u - view->fade_ms * 255u / YZX_PAUSE_FADE_MS);
    }
    return 0;
}

void yzx_draw_ember(yzx_surf_t *s, int cx, int cy, uint32_t anim_ms, uint8_t strength)
{
    if (strength == 0) {
        return;
    }
    uint8_t r, g, b;
    yzx_ember_rgb(anim_ms, &r, &g, &b);
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            int d2 = dx * dx + dy * dy;
            uint8_t cov = d2 <= 1 ? 255 : (d2 <= 2 ? 180 : (d2 == 4 ? 70 : 0));
            if (cov == 0) {
                continue;
            }
            uint8_t a = (uint8_t)((unsigned)cov * strength / 255u);
            if (dx == 0 && dy == 0) {
                yzx_blend(s, cx, cy, YZX_EMBER_CORE_R, YZX_EMBER_CORE_G, YZX_EMBER_CORE_B, a);
            } else {
                yzx_blend(s, cx + dx, cy + dy, r, g, b, a);
            }
        }
    }
}

static uint32_t utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    if (*s == 0) {
        return 0;
    }
    if (*s < 0x80u) {
        *ps += 1;
        return *s;
    }
    if ((*s & 0xE0u) == 0xC0u && s[1]) {
        uint32_t cp = ((uint32_t)(*s & 0x1Fu) << 6) | (s[1] & 0x3Fu);
        *ps += 2;
        return cp;
    }
    if ((*s & 0xF0u) == 0xE0u && s[1] && s[2]) {
        uint32_t cp = ((uint32_t)(*s & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
        *ps += 3;
        return cp;
    }
    *ps += 1;
    return 0xFFFDu;
}

static void blit_glyph(yzx_surf_t *s, const yzx_font_t *font, const yzx_glyph_t *glyph,
                       int x, int y, uint8_t cr, uint8_t cg, uint8_t cb)
{
    int stride = (glyph->w + 1) / 2;
    x += glyph->xoff;
    y += glyph->yoff;
    for (int row = 0; row < glyph->h; row++) {
        const uint8_t *bits = font->bits + glyph->ofs + (uint32_t)row * (uint32_t)stride;
        for (int col = 0; col < glyph->w; col++) {
            uint8_t byte = bits[col / 2];
            uint8_t nib = (col & 1) ? (byte & 0x0Fu) : (byte >> 4);
            if (nib == 0) {
                continue;
            }
            yzx_blend(s, x + col, y + row, cr, cg, cb, (uint8_t)(nib * 17));
        }
    }
}

static int draw_text(yzx_surf_t *s, const yzx_font_t *font, const char *utf8, int x, int baseline,
                     uint8_t cr, uint8_t cg, uint8_t cb)
{
    const char *p = utf8;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        if (cp == 0) {
            break;
        }
        const yzx_glyph_t *glyph = yzx_font_find(font, cp);
        if (glyph) {
            blit_glyph(s, font, glyph, x, baseline, cr, cg, cb);
            x += glyph->adv;
        }
    }
    return x;
}

static void draw_centered(yzx_surf_t *s, const yzx_font_t *font, const char *utf8, int baseline,
                          uint8_t cr, uint8_t cg, uint8_t cb)
{
    int width = yzx_text_width(font, utf8, 0);
    draw_text(s, font, utf8, (YZX_SCREEN_W - width) / 2, baseline, cr, cg, cb);
}

static void draw_stick(yzx_surf_t *s, int tip, int cold_cap)
{
    if (tip >= YZX_STICK_BASE_Y) {
        return;
    }
    for (int y = tip; y <= YZX_STICK_BASE_Y; y++) {
        uint8_t r = YZX_STICK_R;
        uint8_t g = YZX_STICK_G;
        uint8_t b = YZX_STICK_B;
        if (cold_cap && y < tip + 6) {
            r = YZX_COLD_TIP_R;
            g = YZX_COLD_TIP_G;
            b = YZX_COLD_TIP_B;
        } else if (!cold_cap && y < tip + 7) {
            r = YZX_ASH_HEAD_R;
            g = YZX_ASH_HEAD_G;
            b = YZX_ASH_HEAD_B;
        }
        yzx_blend(s, YZX_CX, y, r, g, b, 255);
        yzx_blend(s, YZX_CX - 1, y, r, g, b, 210);
        yzx_blend(s, YZX_CX + 1, y, r, g, b, 160);
    }
}

static void draw_smoke(yzx_surf_t *s, int tip_y, uint32_t anim_ms, uint8_t strength)
{
    if (strength == 0 || tip_y < 8) {
        return;
    }
    uint32_t loop = YZX_SMOKE_LOOP_MS;
    int phase = (int)((anim_ms % loop) * 256u / loop);
    int flow = (int)((anim_ms / 28u) & 255u);
    for (int wisp = 0; wisp < 2; wisp++) {
        int amp = wisp == 0 ? YZX_SMOKE_SWAY_PX : 7;
        int height = wisp == 0 ? YZX_SMOKE_H_PX : 58;
        int wobble = yzx_sin256(phase + wisp * 80);
        for (int i = 0; i < height; i++) {
            int t = i * 256 / height;
            int local = yzx_sin256(flow + i * 9 + wisp * 40);
            int x = YZX_CX + (wobble * amp * t) / (256 * 256) + (local * t) / (256 * 64);
            int y = tip_y - i;
            int fade = 200 - (t * 3) / 5;
            int a = fade * strength / 255;
            if (wisp == 1) {
                a = a * 3 / 5;
            }
            if (a < 8) {
                continue;
            }
            if (a > 150) {
                a = 150;
            }
            yzx_blend(s, x, y, YZX_SMOKE_R, YZX_SMOKE_G, YZX_SMOKE_B, (uint8_t)a);
        }
    }
}

static int show_full_stick(yzx_phase_t phase)
{
    return phase == YZX_COLD || phase == YZX_SETTING || phase == YZX_IGNITING;
}

void yzx_draw_dynamic(yzx_surf_t *s, const yzx_view_t *view)
{
    int full = show_full_stick(view->phase);
    int tip = full ? YZX_TIP_Y_FULL : yzx_tip_y(view->remaining_ms, view->duration_ms);
    uint8_t smoke = yzx_smoke_strength(view);
    uint8_t ember = yzx_ember_strength(view);
    int cold_cap = view->phase == YZX_PAUSED && ember == 0;

    if (view->phase != YZX_BURNED) {
        int ash = view->phase == YZX_BURNING || view->phase == YZX_RELIGHT ||
                  (view->phase == YZX_IGNITING && ember > 40);
        if (cold_cap || !ash) {
            draw_stick(s, tip, cold_cap);
        } else {
            draw_stick(s, tip + 3, 0);
        }
        if (smoke) {
            draw_smoke(s, tip, view->anim_ms, smoke);
        }
        if (ember) {
            yzx_draw_ember(s, YZX_CX, tip, view->anim_ms, ember);
        }
    } else if (smoke) {
        draw_smoke(s, 233, view->anim_ms, smoke);
    }

    if (view->phase == YZX_BURNED) {
        draw_centered(s, &yzx_font_title, YZX_COPY_BURNED_TITLE, YZX_EPITAPH_BASELINE,
                      YZX_INK_R, YZX_INK_G, YZX_INK_B);
        draw_centered(s, &yzx_font_body, YZX_COPY_BURNED_HINT, YZX_HINT_BASELINE,
                      YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
        return;
    }

    if (view->phase == YZX_COLD) {
        draw_text(s, &yzx_font_title, YZX_COPY_TITLE, YZX_TITLE_X, YZX_TITLE_BASELINE,
                  YZX_INK_R, YZX_INK_G, YZX_INK_B);
    }

    if (view->phase == YZX_COLD || view->phase == YZX_SETTING) {
        char label[16];
        int hide = view->phase == YZX_SETTING && view->flash_ms > 80u;
        if (!hide) {
            yzx_format_minutes(view->minutes, label);
            int width = yzx_text_width(&yzx_font_duration, label, 0);
            int x = (YZX_SCREEN_W - width) / 2;
            if (view->phase == YZX_SETTING) {
                int minus_w = yzx_text_width(&yzx_font_body, YZX_COPY_MINUS, 0);
                draw_text(s, &yzx_font_body, YZX_COPY_MINUS, x - 8 - minus_w, YZX_DURATION_BASELINE,
                          YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
                draw_text(s, &yzx_font_body, YZX_COPY_PLUS, x + width + 8, YZX_DURATION_BASELINE,
                          YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
            }
            draw_text(s, &yzx_font_duration, label, x, YZX_DURATION_BASELINE,
                      YZX_INK_R, YZX_INK_G, YZX_INK_B);
        }
        draw_centered(s, &yzx_font_body,
                      view->phase == YZX_COLD ? YZX_COPY_SET_HINT : YZX_COPY_IGNITE_HINT,
                      YZX_HINT_BASELINE, YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
        return;
    }

    char clock[6];
    yzx_format_clock(view->remaining_ms, clock);
    int time_y = view->phase == YZX_PAUSED ? YZX_PAUSE_TIME_BASELINE : YZX_TIME_BASELINE;
    draw_centered(s, &yzx_font_time, clock, time_y, YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
    if (view->phase == YZX_PAUSED) {
        int w1 = yzx_text_width(&yzx_font_body, YZX_COPY_PAUSE_STATUS, 0);
        int w2 = yzx_text_width(&yzx_font_body, YZX_COPY_DOT, 0);
        int w3 = yzx_text_width(&yzx_font_body, YZX_COPY_PAUSE_HINT, 0);
        int x = (YZX_SCREEN_W - (w1 + w2 + w3)) / 2;
        x = draw_text(s, &yzx_font_body, YZX_COPY_PAUSE_STATUS, x, YZX_PAUSE_STATUS_BASELINE,
                      YZX_INK_R, YZX_INK_G, YZX_INK_B);
        x = draw_text(s, &yzx_font_body, YZX_COPY_DOT, x, YZX_PAUSE_STATUS_BASELINE,
                      YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
        draw_text(s, &yzx_font_body, YZX_COPY_PAUSE_HINT, x, YZX_PAUSE_STATUS_BASELINE,
                  YZX_SECONDARY_R, YZX_SECONDARY_G, YZX_SECONDARY_B);
    }
}
