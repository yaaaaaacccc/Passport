#ifndef YZX_GEOM_H
#define YZX_GEOM_H

#include <stdint.h>

/* 香长只由剩余 / 设定决定。0 剩余是沙面上的短香头，不是 0，也不是 y=276。 */
int yzx_stick_len_px(uint32_t remaining_ms, uint32_t duration_ms);
int yzx_tip_y(uint32_t remaining_ms, uint32_t duration_ms);

#endif
