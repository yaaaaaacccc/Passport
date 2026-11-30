#ifndef YZX_BG_ASSET_H
#define YZX_BG_ASSET_H

#include <stdint.h>

#include "yzx_config.h"

/* 源图缩到 240×320 的 RGB565。desk 已去掉满长香；burned 保留 v4 灰堆和短香头。 */
extern const uint16_t yzx_bg_desk[YZX_SCREEN_W * YZX_SCREEN_H];
extern const uint16_t yzx_bg_burned[YZX_SCREEN_W * YZX_SCREEN_H];

#endif
