#ifndef BOARD_DISPLAY_H
#define BOARD_DISPLAY_H

#include "esp_err.h"
#include <stdint.h>

esp_err_t board_display_init(void);
void board_backlight(int percent);
esp_err_t board_flush(int y, int h, const uint16_t *logical565);

#endif
