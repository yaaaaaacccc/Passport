// BLUFI over NimBLE. Broadcast name matches the FoloToy provisioning demo.
// Wi-Fi ownership stays in wifi_sta so stopping BLE does not drop an existing STA link.
#include "blufi_prov.h"

#include "blufi_security.h"
#include "wifi_sta.h"

#include "esp_blufi.h"
#include "esp_blufi_api.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include <string.h>

static const char *TAG = "blufi";
static const char DEVICE_NAME[] = "BLUFI_FoloPassport";

#define BLUFI_AP_LIST_COUNT 8

static bool s_running;
static bool s_ble_connected;
static bool s_host_inited;
static bool s_host_running;
static bool s_gatt;
static bool s_btc;
static bool s_profile;
static SemaphoreHandle_t s_host_stopped;

static char s_report_ssid[33];

static void send_report(esp_blufi_sta_conn_state_t state) {
    wifi_copy_ssid(s_report_ssid, sizeof(s_report_ssid));
    esp_blufi_extra_info_t info = {0};
    size_t n = strnlen(s_report_ssid, sizeof(s_report_ssid));
    if (n > 0) {
        info.sta_ssid = (uint8_t *)s_report_ssid;
        info.sta_ssid_len = n;
    }
    esp_blufi_send_wifi_conn_report(WIFI_MODE_STA, state, 0, &info);
}

static void on_ip(void) {
    if (s_ble_connected) send_report(ESP_BLUFI_STA_CONN_SUCCESS);
}

static void on_disc(void) {
    if (s_ble_connected && !wifi_is_connected()) send_report(ESP_BLUFI_STA_CONN_FAIL);
}

static void on_scan(void) {
    static wifi_ap_record_t records[BLUFI_AP_LIST_COUNT];
    static esp_blufi_ap_record_t list[BLUFI_AP_LIST_COUNT];
    uint16_t count = BLUFI_AP_LIST_COUNT;
    memset(records, 0, sizeof(records));
    memset(list, 0, sizeof(list));
    if (wifi_copy_scan(records, &count) != ESP_OK) {
        esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
        return;
    }
    for (uint16_t i = 0; i < count; i++) {
        list[i].rssi = records[i].rssi;
        memcpy(list[i].ssid, records[i].ssid, sizeof(list[i].ssid));
    }
    if (s_ble_connected) esp_blufi_send_wifi_list(count, list);
}

static void blufi_reset(int reason) {
    ESP_LOGE(TAG, "NimBLE reset %d", reason);
}

static void blufi_sync(void) {
    int rc = esp_blufi_profile_init();
    if (rc == 0) s_profile = true;
    else ESP_LOGE(TAG, "profile init %d", rc);
}

static void host_task(void *arg) {
    (void)arg;
    nimble_port_run();
    if (s_host_stopped) xSemaphoreGive(s_host_stopped);
    nimble_port_freertos_deinit();
}

static void blufi_event(esp_blufi_cb_event_t event, esp_blufi_cb_param_t *param) {
    switch (event) {
    case ESP_BLUFI_EVENT_INIT_FINISH:
        esp_blufi_adv_start_with_name(DEVICE_NAME);
        ESP_LOGI(TAG, "正在广播 %s", DEVICE_NAME);
        break;
    case ESP_BLUFI_EVENT_BLE_CONNECT:
        s_ble_connected = true;
        esp_blufi_adv_stop();
        if (blufi_security_init() != 0) ESP_LOGE(TAG, "安全协商内存不足");
        break;
    case ESP_BLUFI_EVENT_BLE_DISCONNECT:
        s_ble_connected = false;
        blufi_security_deinit();
        esp_blufi_adv_start_with_name(DEVICE_NAME);
        break;
    case ESP_BLUFI_EVENT_SET_WIFI_OPMODE:
        esp_wifi_set_mode(WIFI_MODE_STA);
        break;
    case ESP_BLUFI_EVENT_RECV_STA_SSID:
        if (!param || wifi_set_ssid_raw(param->sta_ssid.ssid, param->sta_ssid.ssid_len) != ESP_OK) {
            esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
        } else {
            ESP_LOGI(TAG, "收到 SSID，等待密码（不记录密码）");
        }
        break;
    case ESP_BLUFI_EVENT_RECV_STA_PASSWD:
        if (!param || wifi_set_pass_raw(param->sta_passwd.passwd, param->sta_passwd.passwd_len) != ESP_OK) {
            esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
        }
        break;
    case ESP_BLUFI_EVENT_RECV_STA_BSSID:
        break;
    case ESP_BLUFI_EVENT_REQ_CONNECT_TO_AP:
        if (wifi_connect_current() != ESP_OK) esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
        break;
    case ESP_BLUFI_EVENT_REQ_DISCONNECT_FROM_AP:
    case ESP_BLUFI_EVENT_DEAUTHENTICATE_STA:
        wifi_disconnect_sta();
        break;
    case ESP_BLUFI_EVENT_GET_WIFI_STATUS:
        if (wifi_is_connected()) send_report(ESP_BLUFI_STA_CONN_SUCCESS);
        else send_report(ESP_BLUFI_STA_CONN_FAIL);
        break;
    case ESP_BLUFI_EVENT_GET_WIFI_LIST:
        if (wifi_scan_start() != ESP_OK) esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
        break;
    case ESP_BLUFI_EVENT_RECV_SLAVE_DISCONNECT_BLE:
        esp_blufi_disconnect();
        break;
    case ESP_BLUFI_EVENT_REPORT_ERROR:
        if (param) esp_blufi_send_error_info(param->report_error.state);
        break;
    default:
        break;
    }
}

static esp_blufi_callbacks_t s_callbacks = {
    .event_cb = blufi_event,
    .negotiate_data_handler = blufi_negotiate,
    .encrypt_func = blufi_encrypt,
    .decrypt_func = blufi_decrypt,
    .checksum_func = blufi_checksum,
};

esp_err_t blufi_prov_start(void) {
    if (s_running) return ESP_OK;
    esp_err_t err = wifi_stack_init();
    if (err != ESP_OK) return err;
    wifi_set_hooks(on_ip, on_disc, on_scan);
    err = esp_blufi_register_callbacks(&s_callbacks);
    if (err != ESP_OK) return err;
    err = nimble_port_init();
    if (err != ESP_OK) return err;
    s_host_inited = true;
    s_host_stopped = xSemaphoreCreateBinary();
    if (!s_host_stopped) return ESP_ERR_NO_MEM;
    ble_hs_cfg.reset_cb = blufi_reset;
    ble_hs_cfg.sync_cb = blufi_sync;
    ble_hs_cfg.gatts_register_cb = esp_blufi_gatt_svr_register_cb;
    if (esp_blufi_gatt_svr_init() != 0) return ESP_FAIL;
    s_gatt = true;
    if (ble_svc_gap_device_name_set(DEVICE_NAME) != 0) return ESP_FAIL;
    esp_blufi_btc_init();
    s_btc = true;
    err = esp_nimble_enable(host_task);
    if (err != ESP_OK) return err;
    s_host_running = true;
    s_running = true;
    ESP_LOGI(TAG, "BLUFI 已启动");
    return ESP_OK;
}

bool blufi_prov_running(void) { return s_running; }
const char *blufi_device_name(void) { return DEVICE_NAME; }
