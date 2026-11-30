#pragma once

#include "esp_err.h"
#include <stddef.h>

// 只读打开 cardid 分区。失败时不擦除、不写入。
esp_err_t cardid_read(char *sn, size_t sn_len, char *hw, size_t hw_len);
