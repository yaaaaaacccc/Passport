#ifndef MW_COLOR_H
#define MW_COLOR_H

#include <stdint.h>

static inline uint16_t mw_rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((uint16_t)(r >> 3) << 11) |
                      ((uint16_t)(g >> 2) << 5) |
                      (uint16_t)(b >> 3));
}

static inline uint16_t mw_blend565(uint16_t dst, uint16_t src, uint8_t alpha)
{
    if (alpha == 0) return dst;
    if (alpha == 255) return src;
    uint32_t a = alpha;
    uint32_t ia = 255u - a;
    uint32_t sr = (src >> 11) & 0x1Fu;
    uint32_t sg = (src >> 5) & 0x3Fu;
    uint32_t sb = src & 0x1Fu;
    uint32_t dr = (dst >> 11) & 0x1Fu;
    uint32_t dg = (dst >> 5) & 0x3Fu;
    uint32_t db = dst & 0x1Fu;
    uint32_t r = (sr * a + dr * ia + 127u) / 255u;
    uint32_t g = (sg * a + dg * ia + 127u) / 255u;
    uint32_t b = (sb * a + db * ia + 127u) / 255u;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t mw_lerp565(uint16_t c0, uint16_t c1, int t256)
{
    if (t256 <= 0) return c0;
    if (t256 >= 256) return c1;
    return mw_blend565(c0, c1, (uint8_t)((t256 * 255) >> 8));
}

#endif
