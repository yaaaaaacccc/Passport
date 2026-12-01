#ifndef BOARD_BATTERY_H
#define BOARD_BATTERY_H

#include "driver/i2c_master.h"
#include "esp_err.h"

esp_err_t board_i2c_init(void);
i2c_master_bus_handle_t board_i2c_bus(void);

esp_err_t board_battery_init(void);
int board_battery_soc(void); /* returns 0..100, or -1 if unavailable */

#endif
