#ifndef YZX_FONT_H
#define YZX_FONT_H

#include <stdint.h>

typedef struct {
    uint32_t cp;
    uint8_t w;
    uint8_t h;
    uint8_t adv;
    int8_t xoff;
    int8_t yoff;
    uint32_t ofs;
} yzx_glyph_t;

typedef struct {
    const yzx_glyph_t *glyphs;
    const uint8_t *bits;
    int count;
    int line_h;
} yzx_font_t;

extern const yzx_font_t yzx_font_body;
extern const yzx_font_t yzx_font_title;
extern const yzx_font_t yzx_font_duration;
extern const yzx_font_t yzx_font_time;

const yzx_glyph_t *yzx_font_find(const yzx_font_t *font, uint32_t cp);
int yzx_font_has_utf8(const yzx_font_t *font, const char *utf8);
int yzx_text_width(const yzx_font_t *font, const char *utf8, int track);

#endif
