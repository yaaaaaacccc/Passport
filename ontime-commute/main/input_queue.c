#include "input_queue.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static QueueHandle_t s_q;

void input_queue_init(void) {
    if (!s_q) s_q = xQueueCreate(24, sizeof(input_ev_t));
}

void input_push(int btn, int press) {
    if (!s_q) return;
    input_ev_t ev = {(uint8_t)btn, (uint8_t)press};
    xQueueSend(s_q, &ev, 0);
}

bool input_pop(input_ev_t *out) {
    if (!s_q || !out) return false;
    return xQueueReceive(s_q, out, 0) == pdTRUE;
}
