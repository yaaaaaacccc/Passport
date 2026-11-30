#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t btn;
    uint8_t press; // 0=release, 1=press, 2=long press
} input_ev_t;

void input_queue_init(void);
void input_push(int btn, int press);
bool input_pop(input_ev_t *out);
