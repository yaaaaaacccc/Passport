#ifndef MW_DRAW_H
#define MW_DRAW_H

#include "mw_session.h"

#include <stdint.h>

typedef struct {
    uint16_t *px;
    int stride;
    int w;
    int h;
    int y0; /* top scanline of this strip in screen coordinates */
} mw_surf_t;

void mw_draw_strip(mw_surf_t *s, const mw_view_t *v);

#endif
