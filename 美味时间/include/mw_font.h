#ifndef MW_FONT_H
#define MW_FONT_H

#include <stdint.h>

typedef struct {
    uint32_t cp;
    uint8_t w;
    uint8_t h;
    int8_t adv;
    int8_t xoff;
    int8_t yoff;
    uint32_t ofs;
} mw_glyph_t;

typedef struct {
    const mw_glyph_t *glyphs;
    const uint8_t *bits;
    uint16_t count;
    uint8_t line_h;
} mw_font_t;

extern const mw_font_t mw_font_mono_34;
extern const mw_font_t mw_font_mono_30;
extern const mw_font_t mw_font_title_14;
extern const mw_font_t mw_font_ui_12;
extern const mw_font_t mw_font_cap_10;

const mw_glyph_t *mw_font_lookup(const mw_font_t *font, uint32_t cp);
int mw_font_measure_utf8(const mw_font_t *font, const char *utf8);

#endif
