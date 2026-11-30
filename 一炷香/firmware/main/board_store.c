#include "board_store.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "yzx_store";

static esp_err_t open_nvs(nvs_handle_t *out, nvs_open_mode_t mode)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE(TAG, "NVS 不可用 (%s)，不擦除，时长用默认值", esp_err_to_name(err));
        return err;
    }
    if (err != ESP_OK) {
        return err;
    }
    return nvs_open("yzx", mode, out);
}

esp_err_t board_store_load(uint8_t *minutes)
{
    nvs_handle_t handle;
    esp_err_t err = open_nvs(&handle, NVS_READONLY);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_get_u8(handle, "minutes", minutes);
    nvs_close(handle);
    return err;
}

esp_err_t board_store_save(uint8_t minutes)
{
    nvs_handle_t handle;
    esp_err_t err = open_nvs(&handle, NVS_READWRITE);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_u8(handle, "minutes", minutes);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}
