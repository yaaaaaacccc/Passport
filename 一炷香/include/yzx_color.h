#ifndef YZX_COLOR_H
#define YZX_COLOR_H

#include <stdint.h>

static inline uint16_t yzx_pack565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

static inline void yzx_unpack565(uint16_t c, uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = (uint8_t)(((c >> 11) & 31u) * 255u / 31u);
    *g = (uint8_t)(((c >> 5) & 63u) * 255u / 63u);
    *b = (uint8_t)((c & 31u) * 255u / 31u);
}

#endif
