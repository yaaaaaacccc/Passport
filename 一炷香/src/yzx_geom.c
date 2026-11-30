#include "yzx_geom.h"

#include "yzx_config.h"

int yzx_tip_y(uint32_t remaining_ms, uint32_t duration_ms)
{
    if (duration_ms == 0 || remaining_ms >= duration_ms) {
        return YZX_TIP_Y_FULL;
    }
    uint32_t elapsed = duration_ms - remaining_ms;
    uint32_t dy = (uint32_t)(((uint64_t)(YZX_TIP_Y_MID - YZX_TIP_Y_FULL) * elapsed *
                              YZX_ANCHOR_DURATION) /
                             ((uint64_t)duration_ms * YZX_ANCHOR_ELAPSED));
    int y = YZX_TIP_Y_FULL + (int)dy;
    if (y > YZX_STICK_BASE_Y) {
        y = YZX_STICK_BASE_Y;
    }
    return y;
}

int yzx_stick_len_px(uint32_t remaining_ms, uint32_t duration_ms)
{
    return YZX_STICK_BASE_Y - yzx_tip_y(remaining_ms, duration_ms);
}
