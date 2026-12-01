#ifndef BOARD_INPUT_H
#define BOARD_INPUT_H

#include "esp_err.h"
#include <stdint.h>

esp_err_t board_keys_init(void);
int board_read_mv(void);
uint32_t board_millis(void);

#endif
