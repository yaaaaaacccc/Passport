#include "board_store.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "mw_store";
static int s_nvs_ready;

static esp_err_t ensure_nvs(void)
{
    if (s_nvs_ready) return ESP_OK;
    /* Never call nvs_flash_erase() so existing Wi-Fi/settings stay intact */
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_flash_init failed (%s), skipping persistence", esp_err_to_name(err));
        return err;
    }
    s_nvs_ready = 1;
    return ESP_OK;
}

esp_err_t board_store_load(uint8_t *preset_idx, uint16_t *custom_sec)
{
    esp_err_t err = ensure_nvs();
    if (err != ESP_OK) return err;

    nvs_handle_t h;
    err = nvs_open("mw_time", NVS_READONLY, &h);
    if (err != ESP_OK) return err;

    uint8_t p = 0;
    uint16_t c = 300;
    if (nvs_get_u8(h, "preset", &p) == ESP_OK && preset_idx) {
        *preset_idx = p;
    }
    if (nvs_get_u16(h, "custom", &c) == ESP_OK && custom_sec) {
        *custom_sec = c;
    }
    nvs_close(h);
    return ESP_OK;
}

esp_err_t board_store_save(uint8_t preset_idx, uint16_t custom_sec)
{
    esp_err_t err = ensure_nvs();
    if (err != ESP_OK) return err;

    nvs_handle_t h;
    err = nvs_open("mw_time", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    esp_err_t e1 = nvs_set_u8(h, "preset", preset_idx);
    esp_err_t e2 = nvs_set_u16(h, "custom", custom_sec);
    esp_err_t e3 = (e1 == ESP_OK && e2 == ESP_OK) ? nvs_commit(h) : ESP_FAIL;
    nvs_close(h);
    return e3;
}
