#pragma once

#include <stdbool.h>
#include <stdint.h>

void gold_bank_set_ready(bool nvs_ready);
void gold_bank_load(void);
uint32_t gold_bank_get(void);
void gold_bank_add(uint32_t amount);
bool gold_bank_spend(uint32_t amount);
