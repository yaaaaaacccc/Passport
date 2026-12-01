#include "mw_draw.h"
#include "mw_color.h"
#include "mw_config.h"
#include "mw_font.h"
#include "mw_sin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==================== Low-level strip drawing primitives ==================== */

static inline void put_px(mw_surf_t *s, int x, int y, uint16_t col, uint8_t alpha)
{
    if (alpha == 0) return;
    int ly = y - s->y0;
    if (x < 0 || x >= s->w || ly < 0 || ly >= s->h) return;
    uint16_t *p = &s->px[ly * s->stride + x];
    *p = (alpha == 255) ? col : mw_blend565(*p, col, alpha);
}

static void fill_rect(mw_surf_t *s, int x, int y, int w, int h, uint16_t col, uint8_t alpha)
{
    if (w <= 0 || h <= 0 || alpha == 0) return;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > s->w ? s->w : x + w;
    int y0 = y < s->y0 ? s->y0 : y;
    int y1 = y + h > s->y0 + s->h ? s->y0 + s->h : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    for (int py = y0; py < y1; py++) {
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        if (alpha == 255) {
            for (int px = x0; px < x1; px++) row[px] = col;
        } else {
            for (int px = x0; px < x1; px++) row[px] = mw_blend565(row[px], col, alpha);
        }
    }
}

static void fill_rrect(mw_surf_t *s, int x, int y, int w, int h, int r, uint16_t col, uint8_t alpha)
{
    if (w <= 0 || h <= 0 || alpha == 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;

    int y0 = y < s->y0 ? s->y0 : y;
    int y1 = y + h > s->y0 + s->h ? s->y0 + s->h : y + h;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > s->w ? s->w : x + w;
    if (x0 >= x1 || y0 >= y1) return;

    int r2 = r * r;
    int r_in = (r > 1) ? (r - 1) * (r - 1) : 0;

    for (int py = y0; py < y1; py++) {
        int dy = 0;
        if (py < y + r) dy = (y + r) - py;
        else if (py >= y + h - r) dy = py - (y + h - r - 1);

        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        if (dy == 0) {
            if (alpha == 255) {
                for (int px = x0; px < x1; px++) row[px] = col;
            } else {
                for (int px = x0; px < x1; px++) row[px] = mw_blend565(row[px], col, alpha);
            }
        } else {
            for (int px = x0; px < x1; px++) {
                int dx = 0;
                if (px < x + r) dx = (x + r) - px;
                else if (px >= x + w - r) dx = px - (x + w - r - 1);
                if (dx == 0) {
                    row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
                } else {
                    int d2 = dx * dx + dy * dy;
                    if (d2 <= r_in) {
                        row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
                    } else if (d2 <= r2) {
                        int span = r2 - r_in;
                        uint8_t aa = (uint8_t)(((r2 - d2) * alpha) / (span > 0 ? span : 1));
                        row[px] = mw_blend565(row[px], col, aa);
                    }
                }
            }
        }
    }
}

static void stroke_rrect(mw_surf_t *s, int x, int y, int w, int h, int r, int thick,
                         uint16_t col, uint8_t alpha)
{
    if (w <= 0 || h <= 0 || thick <= 0 || alpha == 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;

    int y0 = y < s->y0 ? s->y0 : y;
    int y1 = y + h > s->y0 + s->h ? s->y0 + s->h : y + h;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > s->w ? s->w : x + w;
    if (x0 >= x1 || y0 >= y1) return;

    int r_out2 = r * r;
    int ri = r - thick;
    if (ri < 0) ri = 0;
    int r_in2 = ri * ri;

    for (int py = y0; py < y1; py++) {
        int top_band = (py < y + thick);
        int bot_band = (py >= y + h - thick);
        int dy = 0;
        if (py < y + r) dy = (y + r) - py;
        else if (py >= y + h - r) dy = py - (y + h - r - 1);

        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = x0; px < x1; px++) {
            int dx = 0;
            if (px < x + r) dx = (x + r) - px;
            else if (px >= x + w - r) dx = px - (x + w - r - 1);

            if (dx == 0 && dy == 0) {
                if (top_band || bot_band || px < x + thick || px >= x + w - thick) {
                    row[px] = mw_blend565(row[px], col, alpha);
                }
            } else if (dx == 0) {
                if (top_band || bot_band) {
                    row[px] = mw_blend565(row[px], col, alpha);
                }
            } else if (dy == 0) {
                if (px < x + thick || px >= x + w - thick) {
                    row[px] = mw_blend565(row[px], col, alpha);
                }
            } else {
                int d2 = dx * dx + dy * dy;
                if (d2 <= r_out2 && d2 >= r_in2) {
                    row[px] = mw_blend565(row[px], col, alpha);
                }
            }
        }
    }
}

static void fill_circle(mw_surf_t *s, int cx, int cy, int r, uint16_t col, uint8_t alpha)
{
    if (r <= 0 || alpha == 0) return;
    int y0 = cy - r;
    int y1 = cy + r;
    if (y0 < s->y0) y0 = s->y0;
    if (y1 >= s->y0 + s->h) y1 = s->y0 + s->h - 1;
    int x0 = cx - r;
    int x1 = cx + r;
    if (x0 < 0) x0 = 0;
    if (x1 >= s->w) x1 = s->w - 1;
    if (y0 > y1 || x0 > x1) return;

    int r2 = r * r;
    int r_in = (r > 1) ? (r - 1) * (r - 1) : 0;
    int span = r2 - r_in;
    if (span <= 0) span = 1;

    for (int py = y0; py <= y1; py++) {
        int dy = py - cy;
        int dy2 = dy * dy;
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = x0; px <= x1; px++) {
            int dx = px - cx;
            int d2 = dx * dx + dy2;
            if (d2 <= r_in) {
                row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
            } else if (d2 <= r2) {
                uint8_t aa = (uint8_t)(((r2 - d2) * alpha) / span);
                row[px] = mw_blend565(row[px], col, aa);
            }
        }
    }
}

static void fill_radial_glow(mw_surf_t *s, int cx, int cy, int rx, int ry,
                             uint16_t col, uint8_t max_alpha)
{
    if (rx <= 0 || ry <= 0 || max_alpha == 0) return;
    int y0 = cy - ry;
    int y1 = cy + ry;
    if (y0 < s->y0) y0 = s->y0;
    if (y1 >= s->y0 + s->h) y1 = s->y0 + s->h - 1;
    int x0 = cx - rx;
    int x1 = cx + rx;
    if (x0 < 0) x0 = 0;
    if (x1 >= s->w) x1 = s->w - 1;
    if (y0 > y1 || x0 > x1) return;

    int32_t inv_rx2 = (1 << 16) / (rx * rx);
    int32_t inv_ry2 = (1 << 16) / (ry * ry);

    for (int py = y0; py <= y1; py++) {
        int32_t dy = py - cy;
        int32_t ny = (dy * dy) * inv_ry2;
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = x0; px <= x1; px++) {
            int32_t dx = px - cx;
            int32_t dist2 = (dx * dx) * inv_rx2 + ny; /* 0..65536 */
            if (dist2 < 65536) {
                int32_t f = 65536 - dist2;
                /* Smooth quadratic falloff */
                int32_t f2 = (f >> 8) * (f >> 8); /* 0..65536 */
                uint8_t a = (uint8_t)((f2 * max_alpha) >> 16);
                if (a > 0) {
                    row[px] = mw_blend565(row[px], col, a);
                }
            }
        }
    }
}

static void fill_tri(mw_surf_t *s, int x0, int y0, int x1, int y1, int x2, int y2,
                     uint16_t col, uint8_t alpha)
{
    int min_y = y0;
    if (y1 < min_y) min_y = y1;
    if (y2 < min_y) min_y = y2;
    int max_y = y0;
    if (y1 > max_y) max_y = y1;
    if (y2 > max_y) max_y = y2;
    int min_x = x0;
    if (x1 < min_x) min_x = x1;
    if (x2 < min_x) min_x = x2;
    int max_x = x0;
    if (x1 > max_x) max_x = x1;
    if (x2 > max_x) max_x = x2;

    if (min_y < s->y0) min_y = s->y0;
    if (max_y >= s->y0 + s->h) max_y = s->y0 + s->h - 1;
    if (min_x < 0) min_x = 0;
    if (max_x >= s->w) max_x = s->w - 1;
    if (min_y > max_y || min_x > max_x) return;

    int area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (area == 0) return;

    for (int py = min_y; py <= max_y; py++) {
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = min_x; px <= max_x; px++) {
            int e0 = (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0);
            int e1 = (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1);
            int e2 = (x0 - x2) * (py - y2) - (y0 - y2) * (px - x2);
            if ((area > 0 && e0 >= 0 && e1 >= 0 && e2 >= 0) ||
                (area < 0 && e0 <= 0 && e1 <= 0 && e2 <= 0)) {
                row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
            }
        }
    }
}

/* Draw an organic flame tongue centered at (cx, base_y) with tip offset sway_x */
static void draw_flame_tongue(mw_surf_t *s, int cx, int base_y, int half_w, int height,
                              int sway_x, uint16_t col, uint8_t alpha)
{
    if (height <= 2 || half_w <= 1 || alpha == 0) return;
    int top_y = base_y - height;
    int y0 = top_y < s->y0 ? s->y0 : top_y;
    int y1 = base_y > s->y0 + s->h - 1 ? s->y0 + s->h - 1 : base_y;
    if (y0 > y1) return;

    for (int py = y0; py <= y1; py++) {
        /* t = 0 at tip, 256 at base */
        int t = ((py - top_y) * 256) / height;
        if (t < 0) t = 0;
        if (t > 256) t = 256;

        /* Teardrop width profile: sin-like bulge around t=180, tapered tip */
        int w_profile;
        if (t < 192) {
            /* Smooth cubic-ish ramp up from 0 to 256 */
            int u = (t * 256) / 192;
            w_profile = (u * (512 - u)) >> 8;
        } else {
            /* Gentle inward curve at bottom */
            int u = t - 192; /* 0..64 */
            w_profile = 256 - ((u * u) >> 6);
        }
        int hw = (half_w * w_profile) >> 8;
        if (hw < 1) hw = 1;

        /* Quadratic sway strongest at tip */
        int inv_t = 256 - t;
        int cur_cx = cx + ((sway_x * inv_t * inv_t) >> 16);

        int lx = cur_cx - hw;
        int rx = cur_cx + hw;
        if (lx < 0) lx = 0;
        if (rx >= s->w) rx = s->w - 1;
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = lx; px <= rx; px++) {
            uint8_t a = alpha;
            if (px == lx || px == rx) a = (uint8_t)(alpha >> 1);
            row[px] = (a == 255) ? col : mw_blend565(row[px], col, a);
        }
    }
}

/* ==================== Text rendering ==================== */

static uint32_t decode_utf8(const char **p)
{
    const uint8_t *s = (const uint8_t *)(*p);
    uint8_t c = s[0];
    if (c == 0) return 0;
    if (c < 0x80u) { *p += 1; return c; }
    if ((c & 0xE0u) == 0xC0u && s[1]) {
        *p += 2;
        return ((uint32_t)(c & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
    }
    if ((c & 0xF0u) == 0xE0u && s[1] && s[2]) {
        *p += 3;
        return ((uint32_t)(c & 0x0Fu) << 12) |
               ((uint32_t)(s[1] & 0x3Fu) << 6) |
               (uint32_t)(s[2] & 0x3Fu);
    }
    *p += 1;
    return c;
}

static void draw_text(mw_surf_t *s, const mw_font_t *font, int x, int baseline_y,
                      const char *utf8, uint16_t col, uint8_t alpha)
{
    if (alpha == 0) return;
    int cur_x = x;
    const char *p = utf8;
    while (*p) {
        uint32_t cp = decode_utf8(&p);
        const mw_glyph_t *g = mw_font_lookup(font, cp);
        if (!g) continue;

        int gx0 = cur_x + g->xoff;
        int gy0 = baseline_y + g->yoff;
        if (gy0 + g->h > s->y0 && gy0 < s->y0 + s->h) {
            int row_bytes = (g->w + 1) >> 1;
            const uint8_t *bits = font->bits + g->ofs;
            int sy0 = gy0 < s->y0 ? s->y0 - gy0 : 0;
            int sy1 = gy0 + g->h > s->y0 + s->h ? s->y0 + s->h - gy0 : g->h;
            for (int ry = sy0; ry < sy1; ry++) {
                uint16_t *dst = &s->px[(gy0 + ry - s->y0) * s->stride];
                const uint8_t *brow = bits + ry * row_bytes;
                for (int rx = 0; rx < g->w; rx++) {
                    int px = gx0 + rx;
                    if (px < 0 || px >= s->w) continue;
                    uint8_t nib = (rx & 1) ? (brow[rx >> 1] & 0x0Fu) : (brow[rx >> 1] >> 4);
                    if (nib == 0) continue;
                    uint8_t a = (uint8_t)((nib * 17u * alpha) / 255u);
                    dst[px] = (a == 255) ? col : mw_blend565(dst[px], col, a);
                }
            }
        }
        cur_x += g->adv;
    }
}

static void draw_text_center(mw_surf_t *s, const mw_font_t *font, int cx, int baseline_y,
                             const char *utf8, uint16_t col, uint8_t alpha)
{
    int w = mw_font_measure_utf8(font, utf8);
    draw_text(s, font, cx - w / 2, baseline_y, utf8, col, alpha);
}

/* ==================== Crisp Vector Icons ==================== */

static void draw_battery_icon(mw_surf_t *s, int x, int y, int pct)
{
    uint16_t col = MW_COL_EMERALD;
    if (pct >= 0 && pct <= 20) col = MW_COL_ALERT_RED;
    else if (pct >= 0 && pct <= 40) col = MW_COL_WARN_AMBER;

    stroke_rrect(s, x, y, 14, 9, 2, 1, col, 255);
    fill_rect(s, x + 15, y + 3, 2, 3, col, 255);
    int fill_w = (pct < 0) ? 8 : ((pct * 10 + 50) / 100);
    if (fill_w < 1 && pct > 0) fill_w = 1;
    if (fill_w > 10) fill_w = 10;
    fill_rect(s, x + 2, y + 2, fill_w, 5, col, 255);
}

static void draw_speaker_icon(mw_surf_t *s, int x, int y, uint16_t col)
{
    /* Speaker body */
    fill_rect(s, x, y + 3, 3, 5, col, 255);
    fill_tri(s, x + 2, y + 3, x + 7, y, x + 7, y + 10, col, 255);
    fill_tri(s, x + 2, y + 3, x + 2, y + 7, x + 7, y + 10, col, 255);
    /* Sound wave arc */
    put_px(s, x + 9, y + 2, col, 220);
    put_px(s, x + 10, y + 3, col, 255);
    put_px(s, x + 10, y + 4, col, 255);
    put_px(s, x + 10, y + 5, col, 255);
    put_px(s, x + 10, y + 6, col, 255);
    put_px(s, x + 10, y + 7, col, 255);
    put_px(s, x + 9, y + 8, col, 220);
}

static void draw_mini_flame(mw_surf_t *s, int cx, int cy)
{
    draw_flame_tongue(s, cx, cy + 5, 4, 10, 0, MW_COL_FLAME_OUTER, 255);
    draw_flame_tongue(s, cx, cy + 5, 2, 5, 0, MW_COL_FLAME_INNER, 255);
}

static void draw_mini_bolt(mw_surf_t *s, int cx, int cy, uint16_t col)
{
    fill_tri(s, cx + 1, cy - 5, cx - 4, cy + 1, cx, cy + 1, col, 255);
    fill_tri(s, cx - 1, cy + 6, cx + 4, cy, cx, cy, col, 255);
}

static void draw_wave_arc(mw_surf_t *s, int cx, int cy, int r, int right_side,
                          uint16_t col, uint8_t alpha)
{
    /* Draw vertical curved parenthesis arc spanning -45deg to +45deg */
    for (int a = -110; a <= 110; a += 12) {
        uint32_t ph = (uint32_t)(a & 1023);
        int dx = (r * mw_cos1024(ph)) >> 10;
        int dy = (r * mw_sin1024(ph)) >> 10;
        int px = right_side ? (cx + dx) : (cx - dx);
        int py = cy + dy;
        put_px(s, px, py, col, alpha);
        put_px(s, px + (right_side ? 1 : -1), py, col, (uint8_t)(alpha * 2 / 3));
    }
}

/* ==================== Enamel Pot & Stove Renderer ==================== */

static void draw_stove(mw_surf_t *s, int sy0, uint8_t alpha)
{
    /* Base bar */
    fill_rrect(s, 48, sy0 + 168, 144, 8, 4, MW_COL_STOVE_BASE, alpha);
    /* Burner core */
    fill_rrect(s, 88, sy0 + 161, 64, 7, 3, MW_COL_STOVE_CORE, alpha);
    /* Left angled leg */
    fill_tri(s, 62, sy0 + 168, 70, sy0 + 152, 82, sy0 + 152, MW_COL_POT_BODY, alpha);
    fill_tri(s, 62, sy0 + 168, 82, sy0 + 152, 77, sy0 + 168, MW_COL_POT_BODY, alpha);
    /* Right angled leg */
    fill_tri(s, 178, sy0 + 168, 170, sy0 + 152, 158, sy0 + 152, MW_COL_POT_BODY, alpha);
    fill_tri(s, 178, sy0 + 168, 158, sy0 + 152, 163, sy0 + 168, MW_COL_POT_BODY, alpha);
    /* Top rail */
    fill_rrect(s, 68, sy0 + 150, 104, 4, 2, MW_COL_STOVE_RAIL, alpha);
}

static void draw_pot_handles(mw_surf_t *s, int dx, int dy, uint16_t col, uint8_t alpha)
{
    /* Left loop handle */
    stroke_rrect(s, 36 + dx, 80 + dy, 24, 16, 7, 5, col, alpha);
    /* Right loop handle */
    stroke_rrect(s, 180 + dx, 80 + dy, 24, 16, 7, 5, col, alpha);
}

static void draw_pot_body(mw_surf_t *s, int dx, int dy, uint16_t stroke_col, uint8_t alpha)
{
    int bx = 56 + dx;
    int by = 68 + dy;
    int bw = 128;
    int bh = 82;
    int br = 22; /* rounded bottom corners */

    int y0 = by < s->y0 ? s->y0 : by;
    int y1 = by + bh > s->y0 + s->h ? s->y0 + s->h : by + bh;
    if (y0 >= y1) return;

    int br2 = br * br;

    for (int py = y0; py < y1; py++) {
        int ly = py - by;
        int dy_c = (ly >= bh - br) ? (ly - (bh - br - 1)) : 0;
        uint16_t *row = &s->px[(py - s->y0) * s->stride];

        for (int lx = 0; lx < bw; lx++) {
            int px = bx + lx;
            if (px < 0 || px >= s->w) continue;

            int dx_c = 0;
            if (dy_c > 0) {
                if (lx < br) dx_c = br - lx;
                else if (lx >= bw - br) dx_c = lx - (bw - br - 1);
            }
            int d2 = dx_c * dx_c + dy_c * dy_c;
            if (dx_c > 0 && d2 > br2) continue;

            /* 4-stop horizontal enamel gradient: #353D4A -> #4B5566 -> #313845 -> #242A34 */
            uint16_t col;
            if (lx < 28) {
                col = mw_lerp565(mw_rgb565(0x35, 0x3D, 0x4A), MW_COL_POT_MID, (lx * 256) / 28);
            } else if (lx < 105) {
                col = mw_lerp565(MW_COL_POT_MID, mw_rgb565(0x31, 0x38, 0x45), ((lx - 28) * 256) / 77);
            } else {
                col = mw_lerp565(mw_rgb565(0x31, 0x38, 0x45), MW_COL_POT_DARK, ((lx - 105) * 256) / 23);
            }

            /* 1.5px outline */
            int is_border = (ly == 0 || ly == bh - 1 || lx == 0 || lx == bw - 1);
            if (!is_border && dx_c > 0 && d2 >= (br - 2) * (br - 2)) {
                is_border = 1;
            }
            if (is_border) col = stroke_col;

            row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
        }
    }
}

static void draw_pot_lid(mw_surf_t *s, int dx, int dy, uint16_t stroke_col,
                         uint16_t rim_col, uint16_t knob_col, uint8_t alpha)
{
    /* Brass knob */
    fill_rrect(s, 110 + dx, 34 + dy, 20, 6, 3, knob_col, alpha);
    fill_rrect(s, 116 + dx, 40 + dy, 8, 5, 1, MW_COL_BRASS_DARK, alpha);

    /* Curved dome: y = 43..64, x = 56..184 */
    int top_y = 43 + dy;
    int bot_y = 64 + dy;
    int dome_h = 21;
    int y0 = top_y < s->y0 ? s->y0 : top_y;
    int y1 = bot_y > s->y0 + s->h ? s->y0 + s->h : bot_y;
    for (int py = y0; py < y1; py++) {
        int ly = py - top_y; /* 0..20 */
        /* Elliptical dome arch width */
        int t = ((dome_h - ly) * 256) / dome_h; /* 256 at top, 0 at bottom */
        int inset = (t * t * 38) >> 16; /* 0 at bottom, ~38 at top */
        int lx0 = 56 + dx + inset;
        int lx1 = 184 + dx - inset;
        if (lx0 < 0) lx0 = 0;
        if (lx1 >= s->w) lx1 = s->w - 1;

        uint16_t grad = mw_lerp565(MW_COL_LID_TOP, MW_COL_LID_BOT, (ly * 256) / dome_h);
        uint16_t *row = &s->px[(py - s->y0) * s->stride];
        for (int px = lx0; px <= lx1; px++) {
            uint16_t col = grad;
            if (ly == 0 || px == lx0 || px == lx1) col = stroke_col;
            row[px] = (alpha == 255) ? col : mw_blend565(row[px], col, alpha);
        }
    }

    /* Specular highlight curve on lid */
    if (alpha > 150) {
        fill_rrect(s, 80 + dx, 48 + dy, 46, 2, 1, MW_COL_WHITE, (uint8_t)(alpha / 4));
    }

    /* Rim bar */
    fill_rrect(s, 52 + dx, 61 + dy, 136, 6, 3, rim_col, alpha);
}

static void draw_steam_puff(mw_surf_t *s, int base_cx, int base_y, int r,
                            uint32_t anim_ms, uint32_t period_ms, uint32_t delay_ms,
                            int rise_px, uint16_t col, uint8_t peak_alpha)
{
    uint32_t t = (anim_ms + delay_ms) % period_ms;
    int frac = (int)((t * 256u) / period_ms); /* 0..255 */
    int cy = base_y + 6 - ((rise_px * frac) >> 8);
    int sway = (mw_sin1024((uint32_t)(frac * 4)) * 4) >> 10;
    int cur_r = (r * (180 + ((frac * 120) >> 8))) >> 8;
    if (cur_r < 2) cur_r = 2;

    uint8_t alpha;
    if (frac < 64) {
        alpha = (uint8_t)((frac * peak_alpha) / 64);
    } else if (frac < 180) {
        alpha = peak_alpha;
    } else {
        alpha = (uint8_t)(((256 - frac) * peak_alpha) / 76);
    }
    fill_circle(s, base_cx + sway, cy, cur_r, col, alpha);
}

/* ==================== Top Bar (y = 0..40) ==================== */

static void draw_top_bar(mw_surf_t *s, const mw_view_t *v)
{
    if (s->y0 >= MW_TOP_BAR_H) return;

    char buf[24];

    switch (v->screen) {
    case MW_SCR_IDLE: {
        /* Left: battery icon + % */
        draw_battery_icon(s, 32, 15, v->battery_pct);
        if (v->battery_pct >= 0) {
            snprintf(buf, sizeof(buf), "%d%%", (int)v->battery_pct);
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        uint16_t bcol = MW_COL_EMERALD;
        if (v->battery_pct >= 0 && v->battery_pct <= 20) bcol = MW_COL_ALERT_RED;
        else if (v->battery_pct >= 0 && v->battery_pct <= 40) bcol = MW_COL_WARN_AMBER;
        draw_text(s, &mw_font_cap_10, 52, 23, buf, bcol, 255);

        /* Center: 1/5 pill */
        snprintf(buf, sizeof(buf), "%d/%d", (int)v->preset_idx + 1, MW_PRESET_COUNT);
        fill_rrect(s, 102, 11, 36, 18, 9, MW_COL_WHITE, 22);
        draw_text_center(s, &mw_font_cap_10, 120, 23, buf, MW_COL_SLATE_300, 255);

        /* Right: speaker icon */
        draw_speaker_icon(s, 195, 14, v->audio_on ? MW_COL_SLATE_400 : MW_COL_SLATE_600);
        break;
    }

    case MW_SCR_CUSTOM: {
        draw_text(s, &mw_font_title_14, 32, 25, "自定义时间", MW_COL_WHITE, 255);
        const char *badge = (v->edit_field == 0) ? "1/2 分" : "2/2 秒";
        fill_rrect(s, 156, 11, 52, 18, 9, MW_COL_FLAME_OUTER, 48);
        stroke_rrect(s, 156, 11, 52, 18, 9, 1, MW_COL_FLAME_OUTER, 110);
        draw_text_center(s, &mw_font_cap_10, 182, 23, badge, MW_COL_ORANGE_PALE, 255);
        break;
    }

    case MW_SCR_RUNNING: {
        int tw = mw_font_measure_utf8(&mw_font_ui_12, v->dish_name);
        int pw = tw + 24;
        fill_rrect(s, 32, 10, pw, 20, 10, MW_COL_FLAME_OUTER, 38);
        stroke_rrect(s, 32, 10, pw, 20, 10, 1, MW_COL_FLAME_OUTER, 90);
        /* Pulsing orange dot */
        int pulse = 155 + ((mw_sin1024((v->anim_ms * 1024u) / 1000u) * 100) >> 10);
        fill_circle(s, 42, 20, 3, MW_COL_ORANGE_TEXT, (uint8_t)pulse);
        draw_text(s, &mw_font_ui_12, 50, 24, v->dish_name, MW_COL_ORANGE_PALE, 255);

        draw_speaker_icon(s, 195, 14, MW_COL_ORANGE_TEXT);
        break;
    }

    case MW_SCR_WARNING: {
        int pulse = 185 + ((mw_sin1024((v->anim_ms * 1024u) / 850u) * 70) >> 10);
        fill_rrect(s, 74, 10, 92, 22, 11, MW_COL_WARN_AMBER, (uint8_t)(pulse / 4));
        stroke_rrect(s, 74, 10, 92, 22, 11, 1, MW_COL_WARN_AMBER, (uint8_t)(pulse * 2 / 3));
        fill_circle(s, 88, 21, 3, MW_COL_WARN_AMBER, (uint8_t)pulse);
        draw_text(s, &mw_font_ui_12, 97, 25, "即将出锅", MW_COL_AMBER_PALE, (uint8_t)pulse);
        break;
    }

    case MW_SCR_PAUSED: {
        fill_rrect(s, 78, 10, 84, 21, 10, MW_COL_SLATE_600, 140);
        stroke_rrect(s, 78, 10, 84, 21, 10, 1, MW_COL_SLATE_500, 110);
        /* Crisp pause bars */
        fill_rect(s, 91, 16, 2, 9, MW_COL_SLATE_300, 255);
        fill_rect(s, 95, 16, 2, 9, MW_COL_SLATE_300, 255);
        draw_text(s, &mw_font_ui_12, 104, 24, "已暂停", MW_COL_SLATE_300, 255);
        break;
    }

    case MW_SCR_FINISHED: {
        int pulse = 185 + ((mw_sin1024((v->anim_ms * 1024u) / 600u) * 70) >> 10);
        fill_rrect(s, 76, 10, 88, 22, 11, MW_COL_ALERT_RED, (uint8_t)(pulse / 3));
        stroke_rrect(s, 76, 10, 88, 22, 11, 1, MW_COL_ALERT_RED, (uint8_t)(pulse * 3 / 4));
        fill_circle(s, 90, 21, 3, MW_COL_RED_PALE, (uint8_t)pulse);
        draw_text(s, &mw_font_ui_12, 99, 25, "时间到!", MW_COL_RED_PALE, (uint8_t)pulse);
        break;
    }
    }
}

/* ==================== Main Pot Stage (y = 40..226) ==================== */

static void draw_stage(mw_surf_t *s, const mw_view_t *v)
{
    if (s->y0 + s->h <= MW_STAGE_Y || s->y0 >= MW_DOCK_Y) return;

    int sy0 = MW_STAGE_Y;
    char tbuf[16];

    /* Format remaining time MM:SS (ceiling seconds while counting down) */
    uint32_t disp_sec = (v->remaining_ms + 999u) / 1000u;
    if (v->screen == MW_SCR_FINISHED) disp_sec = 0;
    uint32_t mm = disp_sec / 60u;
    uint32_t ss = disp_sec % 60u;
    if (mm > 99) mm = 99;
    snprintf(tbuf, sizeof(tbuf), "%02u:%02u", (unsigned)mm, (unsigned)ss);

    /* 1. Radial heat / alert glow */
    if (v->screen == MW_SCR_RUNNING) {
        fill_radial_glow(s, 120, sy0 + 162, 68, 20, MW_COL_FLAME_OUTER, 115);
    } else if (v->screen == MW_SCR_WARNING) {
        fill_radial_glow(s, 120, sy0 + 156, 82, 26, MW_COL_WARN_AMBER, 145);
    } else if (v->screen == MW_SCR_FINISHED) {
        fill_radial_glow(s, 120, sy0 + 112, 92, 62, MW_COL_ALERT_RED, 90);
    }

    /* 2. Stove grate */
    uint8_t pot_alpha = (v->screen == MW_SCR_CUSTOM) ? 88 : 255;
    draw_stove(s, sy0, pot_alpha);

    /* 3. Flames */
    if (v->screen == MW_SCR_IDLE) {
        /* Gentle blue pilot flame */
        int p = mw_sin1024((v->anim_ms * 1024u) / 1800u);
        int h = 14 + ((p * 2) >> 10);
        uint8_t pa = (uint8_t)(210 + ((p * 40) >> 10));
        draw_flame_tongue(s, 120, sy0 + 162, 5, h, 0, MW_COL_PILOT_BLUE, pa);
        fill_circle(s, 120, sy0 + 158, 2, MW_COL_PILOT_CORE, pa);
    } else if (v->screen == MW_SCR_RUNNING) {
        int sw1 = (mw_sin1024((v->anim_ms * 1024u) / 560u) * 5) >> 10;
        int dh1 = (mw_cos1024((v->anim_ms * 1024u) / 560u) * 4) >> 10;
        int sw2 = (mw_sin1024((v->anim_ms * 1024u) / 440u + 200u) * 4) >> 10;
        /* Outer flames (#FF5E1A) */
        draw_flame_tongue(s, 96,  sy0 + 163, 12, 28 - dh1 / 2, -sw1, MW_COL_FLAME_OUTER, 230);
        draw_flame_tongue(s, 144, sy0 + 163, 12, 28 + dh1 / 2,  sw1, MW_COL_FLAME_OUTER, 230);
        draw_flame_tongue(s, 120, sy0 + 163, 20, 39 + dh1,      sw1, MW_COL_FLAME_OUTER, 255);
        /* Inner flames (#FFD23F) */
        draw_flame_tongue(s, 99,  sy0 + 163, 6,  18 - dh1 / 2, -sw2, MW_COL_FLAME_INNER, 230);
        draw_flame_tongue(s, 141, sy0 + 163, 6,  18 + dh1 / 2,  sw2, MW_COL_FLAME_INNER, 230);
        draw_flame_tongue(s, 120, sy0 + 163, 10, 26 - dh1 / 2,  sw2, MW_COL_FLAME_INNER, 255);
    } else if (v->screen == MW_SCR_WARNING) {
        int sw1 = (mw_sin1024((v->anim_ms * 1024u) / 280u) * 7) >> 10;
        int dh1 = (mw_cos1024((v->anim_ms * 1024u) / 280u) * 6) >> 10;
        int sw2 = (mw_sin1024((v->anim_ms * 1024u) / 220u + 180u) * 5) >> 10;
        /* Taller, faster warning flames */
        draw_flame_tongue(s, 93,  sy0 + 163, 14, 35 - dh1 / 2, -sw1, MW_COL_FLAME_OUTER, 245);
        draw_flame_tongue(s, 147, sy0 + 163, 14, 35 + dh1 / 2,  sw1, MW_COL_FLAME_OUTER, 245);
        draw_flame_tongue(s, 120, sy0 + 163, 24, 47 + dh1,      sw1, MW_COL_FLAME_OUTER, 255);
        draw_flame_tongue(s, 96,  sy0 + 163, 7,  23 - dh1 / 2, -sw2, MW_COL_FLAME_TIP,   245);
        draw_flame_tongue(s, 144, sy0 + 163, 7,  23 + dh1 / 2,  sw2, MW_COL_FLAME_TIP,   245);
        draw_flame_tongue(s, 120, sy0 + 163, 12, 33 - dh1 / 2,  sw2, MW_COL_FLAME_INNER, 255);
    } else if (v->screen == MW_SCR_PAUSED) {
        int p = mw_sin1024((v->anim_ms * 1024u) / 1800u);
        int h = 18 + ((p * 2) >> 10);
        draw_flame_tongue(s, 120, sy0 + 163, 7, h, 0, MW_COL_PILOT_BLUE, 235);
        draw_flame_tongue(s, 120, sy0 + 162, 3, h / 2 + 2, 0, MW_COL_WARN_AMBER, 255);
    }

    /* 4. Pot offsets & lid animation */
    int pot_dx = 0;
    int pot_dy = sy0;
    int lid_dy = 0;

    if (v->screen == MW_SCR_RUNNING) {
        /* Occasional micro-rock every 2.8s */
        uint32_t cyc = v->anim_ms % 2800u;
        if (cyc >= 1850u) {
            int rock = mw_sin1024(((cyc - 1850u) * 2048u) / 950u);
            lid_dy = -abs((rock * 2) >> 10);
        }
    } else if (v->screen == MW_SCR_WARNING) {
        /* Fast continuous lid rattle */
        int r = mw_sin1024((v->anim_ms * 1024u) / 360u);
        lid_dy = -((abs(r) * 4) >> 10);
    } else if (v->screen == MW_SCR_FINISHED) {
        /* Whole pot shake +/-3px X, -4px Y + lid clatter -10px */
        int sx = mw_sin1024((v->anim_ms * 1024u) / 180u);
        int sy = mw_cos1024((v->anim_ms * 1024u) / 180u);
        pot_dx = (sx * 3) >> 10;
        pot_dy = sy0 - ((abs(sy) * 4) >> 10);
        int cl = mw_sin1024((v->anim_ms * 1024u) / 320u);
        lid_dy = -1 - ((abs(cl) * 10) >> 10);
    } else if (v->screen == MW_SCR_IDLE && v->closing_ms > 0) {
        /* Closing "掀盖散香" animation: lid smoothly settles down from -12px */
        lid_dy = -(int)((v->closing_ms * 12u) / MW_FINISH_CLOSE_MS);
    }

    uint16_t lid_stroke = MW_COL_RIM;
    uint16_t pot_stroke = MW_COL_POT_STROKE;
    uint16_t rim_col = MW_COL_RIM;
    uint16_t knob_col = MW_COL_BRASS_LIGHT;

    if (v->screen == MW_SCR_WARNING) {
        lid_stroke = MW_COL_WARN_AMBER;
        pot_stroke = MW_COL_WARN_AMBER;
    } else if (v->screen == MW_SCR_FINISHED) {
        lid_stroke = MW_COL_FLAME_OUTER;
        pot_stroke = MW_COL_FLAME_OUTER;
        knob_col = MW_COL_FLAME_INNER;
    }

    /* Draw PotGroup */
    draw_pot_handles(s, pot_dx, pot_dy, rim_col, pot_alpha);
    draw_pot_lid(s, pot_dx, pot_dy + lid_dy, lid_stroke, rim_col, knob_col, pot_alpha);
    draw_pot_body(s, pot_dx, pot_dy, pot_stroke, pot_alpha);

    /* 5. Embedded display inside pot (or focused Custom Time editor in 02) */
    if (v->screen == MW_SCR_CUSTOM) {
        /* Focused time editor card: x=34..206, y=64..148 */
        fill_rrect(s, 34, sy0 + 64, 172, 84, 16, MW_COL_CARD_BG, 255);
        stroke_rrect(s, 34, sy0 + 64, 172, 84, 16, 1, MW_COL_SLATE_600, 220);

        int hx = (v->edit_field == 0) ? 48 : 132;
        int hcx = hx + 30;
        fill_rrect(s, hx, sy0 + 78, 60, 56, 11, MW_COL_FLAME_OUTER, 46);
        stroke_rrect(s, hx, sy0 + 78, 60, 56, 11, 2, MW_COL_FLAME_OUTER, 255);

        /* Up / Down indicator triangles */
        fill_tri(s, hcx, sy0 + 69, hcx + 5, sy0 + 75, hcx - 5, sy0 + 75, MW_COL_FLAME_OUTER, 255);
        fill_tri(s, hcx, sy0 + 143, hcx + 5, sy0 + 137, hcx - 5, sy0 + 137, MW_COL_FLAME_OUTER, 255);

        char mbuf[4], sbuf[4];
        snprintf(mbuf, sizeof(mbuf), "%02u", (unsigned)v->edit_min);
        snprintf(sbuf, sizeof(sbuf), "%02u", (unsigned)v->edit_sec);

        draw_text_center(s, &mw_font_mono_34, 78, sy0 + 118, mbuf,
                         v->edit_field == 0 ? MW_COL_ORANGE_TEXT : MW_COL_SLATE_400, 255);
        draw_text_center(s, &mw_font_mono_34, 120, sy0 + 116, ":", MW_COL_SLATE_500, 255);
        draw_text_center(s, &mw_font_mono_34, 162, sy0 + 118, sbuf,
                         v->edit_field == 1 ? MW_COL_ORANGE_TEXT : MW_COL_SLATE_400, 255);
    } else {
        int dx = pot_dx;
        int dy = pot_dy;
        uint16_t disp_border = MW_COL_SLATE_600;
        uint8_t border_a = 255;
        if (v->screen == MW_SCR_RUNNING) { disp_border = MW_COL_FLAME_OUTER; border_a = 140; }
        else if (v->screen == MW_SCR_WARNING) disp_border = MW_COL_WARN_AMBER;
        else if (v->screen == MW_SCR_PAUSED) { disp_border = MW_COL_PILOT_BLUE; border_a = 110; }
        else if (v->screen == MW_SCR_FINISHED) disp_border = MW_COL_ALERT_RED;

        fill_rrect(s, 65 + dx, 79 + dy, 110, 58, 11, MW_COL_BG, 255);
        stroke_rrect(s, 65 + dx, 79 + dy, 110, 58, 11, 1, disp_border, border_a);

        if (v->screen == MW_SCR_IDLE) {
            draw_text_center(s, &mw_font_mono_34, 120 + dx, 120 + dy, tbuf, MW_COL_WHITE, 255);
        } else if (v->screen == MW_SCR_RUNNING || v->screen == MW_SCR_WARNING) {
            uint16_t num_col = (v->screen == MW_SCR_WARNING) ? MW_COL_WARN_AMBER : MW_COL_WHITE;
            uint16_t bar_col = (v->screen == MW_SCR_WARNING) ? MW_COL_WARN_AMBER : MW_COL_FLAME_OUTER;
            draw_text_center(s, &mw_font_mono_34, 120 + dx, 114 + dy, tbuf, num_col, 255);
            /* Progress bar */
            fill_rrect(s, 78 + dx, 123 + dy, 84, 5, 2, mw_rgb565(0x26, 0x2B, 0x36), 255);
            int pw = 0;
            if (v->total_ms > 0) {
                pw = (int)((v->remaining_ms * 84u) / v->total_ms);
            }
            if (pw < 8 && v->remaining_ms > 0) pw = 8;
            if (pw > 84) pw = 84;
            fill_rrect(s, 78 + dx, 123 + dy, pw, 5, 2, bar_col, 255);
        } else if (v->screen == MW_SCR_PAUSED) {
            int blink = 172 + ((mw_sin1024((v->anim_ms * 1024u) / 1400u) * 82) >> 10);
            draw_text_center(s, &mw_font_mono_30, 120 + dx, 111 + dy, tbuf, MW_COL_SLATE_200, (uint8_t)blink);
            draw_text_center(s, &mw_font_cap_10, 120 + dx, 129 + dy, "小火保温", MW_COL_PILOT_BLUE, 255);
        } else if (v->screen == MW_SCR_FINISHED) {
            draw_text_center(s, &mw_font_mono_30, 120 + dx, 111 + dy, "00:00", MW_COL_FLAME_OUTER, 255);
            draw_text_center(s, &mw_font_ui_12, 120 + dx, 130 + dy, "出锅啦!", MW_COL_FLAME_INNER, 255);
        }
    }

    /* 6. Comic vibration arcs (04) & sound wave arcs (06) */
    if (v->screen == MW_SCR_WARNING) {
        int wa = 165 + ((mw_sin1024((v->anim_ms * 1024u) / 600u) * 85) >> 10);
        draw_wave_arc(s, 54, sy0 + 58, 12, 0, MW_COL_WARN_AMBER, (uint8_t)wa);
        draw_wave_arc(s, 54, sy0 + 58, 18, 0, MW_COL_WARN_AMBER, (uint8_t)(wa * 3 / 5));
        draw_wave_arc(s, 186, sy0 + 58, 12, 1, MW_COL_WARN_AMBER, (uint8_t)wa);
        draw_wave_arc(s, 186, sy0 + 58, 18, 1, MW_COL_WARN_AMBER, (uint8_t)(wa * 3 / 5));
    } else if (v->screen == MW_SCR_FINISHED) {
        int wa = 170 + ((mw_sin1024((v->anim_ms * 1024u) / 500u) * 85) >> 10);
        draw_wave_arc(s, 42, sy0 + 92, 18, 0, MW_COL_ALERT_WAVE, (uint8_t)wa);
        draw_wave_arc(s, 42, sy0 + 92, 26, 0, MW_COL_ALERT_WAVE, (uint8_t)(wa * 3 / 5));
        draw_wave_arc(s, 198, sy0 + 92, 18, 1, MW_COL_ALERT_WAVE, (uint8_t)wa);
        draw_wave_arc(s, 198, sy0 + 92, 26, 1, MW_COL_ALERT_WAVE, (uint8_t)(wa * 3 / 5));
    }

    /* 7. Rising steam puffs */
    if (v->screen == MW_SCR_RUNNING) {
        draw_steam_puff(s, 92,  sy0 + 36, 5, v->anim_ms, 2200, 0,    28, MW_COL_SLATE_200, 175);
        draw_steam_puff(s, 122, sy0 + 28, 6, v->anim_ms, 2200, 750,  28, MW_COL_WHITE,     190);
        draw_steam_puff(s, 148, sy0 + 36, 5, v->anim_ms, 2200, 1400, 28, MW_COL_SLATE_200, 175);
    } else if (v->screen == MW_SCR_WARNING) {
        draw_steam_puff(s, 80,  sy0 + 36, 5, v->anim_ms, 1200, 0,   32, MW_COL_WHITE, 200);
        draw_steam_puff(s, 105, sy0 + 28, 6, v->anim_ms, 1200, 300, 32, MW_COL_WHITE, 220);
        draw_steam_puff(s, 132, sy0 + 26, 7, v->anim_ms, 1200, 550, 32, MW_COL_WHITE, 230);
        draw_steam_puff(s, 158, sy0 + 36, 5, v->anim_ms, 1200, 850, 32, MW_COL_WHITE, 200);
    } else if (v->screen == MW_SCR_FINISHED) {
        draw_steam_puff(s, 68,  sy0 + 48, 6, v->anim_ms, 820, 0,   38, MW_COL_WHITE, 235);
        draw_steam_puff(s, 96,  sy0 + 34, 8, v->anim_ms, 820, 200, 38, MW_COL_WHITE, 245);
        draw_steam_puff(s, 122, sy0 + 28, 9, v->anim_ms, 820, 100, 38, MW_COL_WHITE, 250);
        draw_steam_puff(s, 148, sy0 + 34, 7, v->anim_ms, 820, 350, 38, MW_COL_WHITE, 240);
        draw_steam_puff(s, 172, sy0 + 48, 6, v->anim_ms, 820, 150, 38, MW_COL_WHITE, 235);
    } else if (v->screen == MW_SCR_IDLE && v->closing_ms > 0) {
        uint8_t ca = (uint8_t)((v->closing_ms * 220u) / MW_FINISH_CLOSE_MS);
        int lift = (int)(((MW_FINISH_CLOSE_MS - v->closing_ms) * 24u) / MW_FINISH_CLOSE_MS);
        fill_circle(s, 96,  sy0 + 34 - lift, 6, MW_COL_WHITE, ca);
        fill_circle(s, 122, sy0 + 26 - lift, 8, MW_COL_WHITE, ca);
        fill_circle(s, 148, sy0 + 34 - lift, 6, MW_COL_WHITE, ca);
    }
}

/* ==================== Bottom Dock (y = 226..304) ==================== */

static void draw_hint_bar_bg(mw_surf_t *s)
{
    fill_rrect(s, 28, 276, 184, 22, 8, MW_COL_WHITE, 14);
}

static void draw_updown_arrows(mw_surf_t *s, int x, int y, uint16_t col)
{
    fill_tri(s, x + 3, y,     x + 6, y + 4, x, y + 4, col, 255);
    fill_tri(s, x + 10, y + 4, x + 13, y,   x + 7, y, col, 255);
}

static void draw_bottom_dock(mw_surf_t *s, const mw_view_t *v)
{
    if (s->y0 + s->h <= MW_DOCK_Y) return;

    switch (v->screen) {
    case MW_SCR_IDLE: {
        /* Preset selector pill: x=28..212, y=228..258 */
        fill_rrect(s, 28, 228, 184, 28, 14, MW_COL_PILL_BG, 255);
        stroke_rrect(s, 28, 228, 184, 28, 14, 1, MW_COL_WHITE, 30);
        /* Left / Right arrows */
        fill_tri(s, 39, 242, 45, 238, 45, 246, MW_COL_SLATE_400, 255);
        fill_tri(s, 201, 242, 195, 238, 195, 246, MW_COL_SLATE_400, 255);
        draw_text_center(s, &mw_font_title_14, 120, 247, v->dish_name, MW_COL_WHITE, 255);

        /* 5 indicator dots at y=264 */
        int total_w = 12 + 4 * 4 + 4 * 6; /* active 12px, 4 inactive 4px, 6px gaps = 52px */
        int dx = 120 - total_w / 2;
        for (int i = 0; i < MW_PRESET_COUNT; i++) {
            int w = (i == v->preset_idx) ? 12 : 4;
            uint16_t col = (i == v->preset_idx) ? MW_COL_FLAME_OUTER : MW_COL_SLATE_600;
            fill_rrect(s, dx, 263, w, 4, 2, col, 255);
            dx += w + 6;
        }

        /* Key hint bar */
        draw_hint_bar_bg(s);
        draw_updown_arrows(s, 36, 285, MW_COL_SLATE_300);
        draw_text(s, &mw_font_cap_10, 52, 291, "切换", MW_COL_SLATE_300, 255);
        fill_circle(s, 96, 287, 3, MW_COL_ORANGE_TEXT, 255);
        draw_text(s, &mw_font_cap_10, 102, 291, "点火", MW_COL_ORANGE_TEXT, 255);
        draw_text(s, &mw_font_cap_10, 162, 291, "长按自定", MW_COL_SLATE_400, 255);
        break;
    }

    case MW_SCR_CUSTOM: {
        fill_rrect(s, 28, 230, 184, 26, 13, MW_COL_PILL_BG, 255);
        stroke_rrect(s, 28, 230, 184, 26, 13, 1, MW_COL_WHITE, 28);
        const char *tip = (v->edit_field == 0)
                              ? "步进 1 分钟 · 按 OK 切秒位"
                              : "步进 1 秒 · 按 OK 点火";
        draw_text_center(s, &mw_font_cap_10, 120, 247, tip, MW_COL_AMBER_PALE, 255);

        draw_hint_bar_bg(s);
        draw_updown_arrows(s, 34, 285, MW_COL_SLATE_300);
        draw_text(s, &mw_font_cap_10, 49, 291, "调数", MW_COL_SLATE_300, 255);
        fill_circle(s, 84, 287, 3, MW_COL_ORANGE_TEXT, 255);
        draw_text(s, &mw_font_cap_10, 90, 291, "确认/切位", MW_COL_ORANGE_TEXT, 255);
        draw_text(s, &mw_font_cap_10, 162, 291, "长按返回", MW_COL_SLATE_400, 255);
        break;
    }

    case MW_SCR_RUNNING: {
        fill_rrect(s, 60, 230, 120, 26, 13, MW_COL_FLAME_OUTER, 38);
        stroke_rrect(s, 60, 230, 120, 26, 13, 1, MW_COL_FLAME_OUTER, 95);
        draw_mini_flame(s, 78, 243);
        draw_text(s, &mw_font_ui_12, 88, 248, "中火烹饪中", MW_COL_ORANGE_PALE, 255);

        draw_hint_bar_bg(s);
        fill_circle(s, 40, 287, 3, MW_COL_ORANGE_TEXT, 255);
        draw_text(s, &mw_font_cap_10, 46, 291, "暂停", MW_COL_ORANGE_TEXT, 255);
        draw_updown_arrows(s, 86, 285, MW_COL_SLATE_400);
        draw_text(s, &mw_font_cap_10, 102, 291, "±1分", MW_COL_SLATE_400, 255);
        draw_text(s, &mw_font_cap_10, 162, 291, "长按结束", MW_COL_SLATE_400, 255);
        break;
    }

    case MW_SCR_WARNING: {
        fill_rrect(s, 68, 230, 104, 26, 13, MW_COL_WARN_AMBER, 50);
        stroke_rrect(s, 68, 230, 104, 26, 13, 1, MW_COL_WARN_AMBER, 125);
        draw_mini_bolt(s, 84, 243, MW_COL_AMBER_PALE);
        draw_text(s, &mw_font_ui_12, 95, 248, "最后冲刺", MW_COL_AMBER_PALE, 255);

        draw_hint_bar_bg(s);
        fill_circle(s, 46, 287, 3, MW_COL_AMBER_PALE, 255);
        draw_text(s, &mw_font_cap_10, 52, 291, "暂停", MW_COL_AMBER_PALE, 255);
        draw_text(s, &mw_font_cap_10, 156, 291, "长按结束", MW_COL_SLATE_400, 255);
        break;
    }

    case MW_SCR_PAUSED: {
        fill_rrect(s, 52, 230, 136, 26, 13, MW_COL_PILOT_BLUE, 34);
        stroke_rrect(s, 52, 230, 136, 26, 13, 1, MW_COL_PILOT_BLUE, 85);
        draw_text_center(s, &mw_font_cap_10, 120, 247, "按 OK 恢复大火", MW_COL_SKY_PALE, 255);

        draw_hint_bar_bg(s);
        fill_circle(s, 50, 287, 3, MW_COL_SKY_PALE, 255);
        draw_text(s, &mw_font_cap_10, 56, 291, "继续", MW_COL_SKY_PALE, 255);
        draw_text(s, &mw_font_cap_10, 154, 291, "长按重置", MW_COL_SLATE_400, 255);
        break;
    }

    case MW_SCR_FINISHED: {
        int pulse = 195 + ((mw_sin1024((v->anim_ms * 1024u) / 600u) * 60) >> 10);
        /* Horizontal orange->red gradient CTA button */
        int bx = 26, by = 244, bw = 188, bh = 38, r = 15;
        int y0 = by < s->y0 ? s->y0 : by;
        int y1 = by + bh > s->y0 + s->h ? s->y0 + s->h : by + bh;
        int r2 = r * r;
        for (int py = y0; py < y1; py++) {
            int dy = 0;
            if (py < by + r) dy = (by + r) - py;
            else if (py >= by + bh - r) dy = py - (by + bh - r - 1);
            uint16_t *row = &s->px[(py - s->y0) * s->stride];
            for (int px = bx; px < bx + bw; px++) {
                int dx = 0;
                if (px < bx + r) dx = (bx + r) - px;
                else if (px >= bx + bw - r) dx = px - (bx + bw - r - 1);
                if (dx > 0 && dy > 0 && dx * dx + dy * dy > r2) continue;
                uint16_t grad = mw_lerp565(mw_rgb565(0xF9, 0x73, 0x16), MW_COL_ALERT_RED,
                                           ((px - bx) * 256) / bw);
                row[px] = mw_blend565(row[px], grad, (uint8_t)pulse);
            }
        }
        draw_text_center(s, &mw_font_ui_12, 120, 268, "按任意键 关火掀盖", MW_COL_WHITE, 255);
        break;
    }
    }
}

void mw_draw_strip(mw_surf_t *s, const mw_view_t *v)
{
    /* Clear strip to pure TFT charcoal black #121418 */
    int total = s->w * s->h;
    for (int i = 0; i < total; i++) {
        s->px[i] = MW_COL_BG;
    }

    draw_top_bar(s, v);
    draw_stage(s, v);
    draw_bottom_dock(s, v);
}
