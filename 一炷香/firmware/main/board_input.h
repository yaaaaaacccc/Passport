#pragma once

#include <stdint.h>

#include "esp_err.h"

esp_err_t board_keys_init(void);
int board_read_mv(void);
uint32_t board_millis(void);
