#ifndef BOARD_STORE_H
#define BOARD_STORE_H

#include "esp_err.h"
#include <stdint.h>

esp_err_t board_store_load(uint8_t *preset_idx, uint16_t *custom_sec);
esp_err_t board_store_save(uint8_t preset_idx, uint16_t custom_sec);

#endif
