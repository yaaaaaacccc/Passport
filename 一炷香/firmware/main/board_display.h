#pragma once

#include <stdint.h>

#include "esp_err.h"

esp_err_t board_display_init(void);
void board_backlight(int percent);
esp_err_t board_flush(int y, int h, const uint16_t *logical565);
