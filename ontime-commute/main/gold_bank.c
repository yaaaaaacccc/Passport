#include "gold_bank.h"

#include "nvs.h"

static uint32_t s_gold;
static bool s_ready;

void gold_bank_set_ready(bool nvs_ready) { s_ready = nvs_ready; }

void gold_bank_load(void) {
    if (!s_ready) return;
    nvs_handle_t h;
    if (nvs_open("commute", NVS_READONLY, &h) != ESP_OK) return;
    nvs_get_u32(h, "gold", &s_gold);
    nvs_close(h);
}

uint32_t gold_bank_get(void) { return s_gold; }

bool gold_bank_spend(uint32_t amount) {
    if (s_gold < amount) return false;
    uint32_t next = s_gold - amount;
    if (s_ready) {
        nvs_handle_t h;
        if (nvs_open("commute", NVS_READWRITE, &h) != ESP_OK) return false;
        esp_err_t err = nvs_set_u32(h, "gold", next);
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
        if (err != ESP_OK) return false;
    }
    s_gold = next;
    return true;
}

void gold_bank_add(uint32_t amount) {
    s_gold += amount;
    if (!s_ready) return;
    nvs_handle_t h;
    if (nvs_open("commute", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u32(h, "gold", s_gold);
    nvs_commit(h);
    nvs_close(h);
}
