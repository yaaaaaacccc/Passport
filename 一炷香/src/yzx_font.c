#include "yzx_font.h"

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
        uint32_t cp = ((uint32_t)(*s & 0x0Fu) << 12) |
                      ((uint32_t)(s[1] & 0x3Fu) << 6) |
                      (s[2] & 0x3Fu);
        *ps += 3;
        return cp;
    }
    if ((*s & 0xF8u) == 0xF0u && s[1] && s[2] && s[3]) {
        uint32_t cp = ((uint32_t)(*s & 0x07u) << 18) |
                      ((uint32_t)(s[1] & 0x3Fu) << 12) |
                      ((uint32_t)(s[2] & 0x3Fu) << 6) |
                      (s[3] & 0x3Fu);
        *ps += 4;
        return cp;
    }
    *ps += 1;
    return 0xFFFDu;
}

const yzx_glyph_t *yzx_font_find(const yzx_font_t *font, uint32_t cp)
{
    for (int i = 0; i < font->count; i++) {
        if (font->glyphs[i].cp == cp) {
            return &font->glyphs[i];
        }
    }
    return 0;
}

int yzx_font_has_utf8(const yzx_font_t *font, const char *utf8)
{
    const char *p = utf8;
    int any = 0;
    for (;;) {
        uint32_t cp = utf8_next(&p);
        if (cp == 0) {
            return any;
        }
        any = 1;
        if (cp == (uint32_t)' ') {
            continue;
        }
        if (!yzx_font_find(font, cp)) {
            return 0;
        }
    }
}

int yzx_text_width(const yzx_font_t *font, const char *utf8, int track)
{
    const char *p = utf8;
    int width = 0;
    int glyphs = 0;
    for (;;) {
        uint32_t cp = utf8_next(&p);
        if (cp == 0) {
            break;
        }
        const yzx_glyph_t *g = yzx_font_find(font, cp);
        int adv = g ? g->adv : font->line_h / 2;
        width += adv;
        glyphs += 1;
    }
    if (glyphs > 1) {
        width += track * (glyphs - 1);
    }
    return width;
}
