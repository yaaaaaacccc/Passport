#pragma once

#include "esp_err.h"
#include <stdbool.h>

esp_err_t blufi_prov_start(void);
bool blufi_prov_running(void);
const char *blufi_device_name(void);
