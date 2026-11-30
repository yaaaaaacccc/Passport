#include "cardid_sn.h"

#include "nvs.h"
#include <string.h>

esp_err_t cardid_read(char *sn, size_t sn_len, char *hw, size_t hw_len) {
    if (sn && sn_len) sn[0] = '\0';
    if (hw && hw_len) hw[0] = '\0';
    nvs_handle_t h;
    esp_err_t err = nvs_open_from_partition("cardid", "folotoy-key", NVS_READONLY, &h);
    if (err != ESP_OK) return err;
    if (sn && sn_len) {
        size_t n = sn_len;
        if (nvs_get_str(h, "DeviceKey", sn, &n) != ESP_OK) sn[0] = '\0';
    }
    if (hw && hw_len) {
        size_t n = hw_len;
        if (nvs_get_str(h, "HardwareVersion", hw, &n) != ESP_OK) hw[0] = '\0';
    }
    nvs_close(h);
    return ESP_OK;
}
