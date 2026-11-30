#ifndef YZX_DRAW_H
#define YZX_DRAW_H

#include <stdint.h>

#include "yzx_session.h"

typedef struct {
    uint16_t *px;
    int stride;
    int w;
    int h;
    int y0;
} yzx_surf_t;

void yzx_blend(yzx_surf_t *s, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void yzx_draw_dynamic(yzx_surf_t *s, const yzx_view_t *view);
void yzx_draw_ember(yzx_surf_t *s, int cx, int cy, uint32_t anim_ms, uint8_t strength);
void yzx_ember_rgb(uint32_t anim_ms, uint8_t *r, uint8_t *g, uint8_t *b);
uint8_t yzx_smoke_strength(const yzx_view_t *view);
uint8_t yzx_ember_strength(const yzx_view_t *view);

#endif
