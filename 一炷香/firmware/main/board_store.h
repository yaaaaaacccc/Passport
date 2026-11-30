#pragma once

#include <stdint.h>

#include "esp_err.h"

/* 只读写本应用的命名空间 yzx / minutes。失败时不擦除 NVS。 */
esp_err_t board_store_load(uint8_t *minutes);
esp_err_t board_store_save(uint8_t minutes);
