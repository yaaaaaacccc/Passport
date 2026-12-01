#include "mw_font.h"

const mw_glyph_t *mw_font_lookup(const mw_font_t *font, uint32_t cp)
{
    int lo = 0;
    int hi = (int)font->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        uint32_t mc = font->glyphs[mid].cp;
        if (mc == cp) {
            return &font->glyphs[mid];
        }
        if (mc < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return 0;
}

static uint32_t next_utf8(const char **p)
{
    const uint8_t *s = (const uint8_t *)(*p);
    uint8_t c = s[0];
    if (c == 0) return 0;
    if (c < 0x80u) {
        *p += 1;
        return c;
    }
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
    if ((c & 0xF8u) == 0xF0u && s[1] && s[2] && s[3]) {
        *p += 4;
        return ((uint32_t)(c & 0x07u) << 18) |
               ((uint32_t)(s[1] & 0x3Fu) << 12) |
               ((uint32_t)(s[2] & 0x3Fu) << 6) |
               (uint32_t)(s[3] & 0x3Fu);
    }
    *p += 1;
    return c;
}

int mw_font_measure_utf8(const mw_font_t *font, const char *utf8)
{
    int w = 0;
    const char *p = utf8;
    while (*p) {
        uint32_t cp = next_utf8(&p);
        const mw_glyph_t *g = mw_font_lookup(font, cp);
        if (g) {
            w += g->adv;
        }
    }
    return w;
}
