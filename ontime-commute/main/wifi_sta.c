#include "wifi_sta.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "lwip/ip4_addr.h"
#include "nvs_flash.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "wifi_sta";

static bool s_nvs;
static bool s_netif_ready;
static bool s_loop_ready;
static bool s_wifi_inited;
static bool s_started;
static bool s_connected;
static bool s_connecting;
static bool s_reconnect;
static int s_retries;
static esp_netif_t *s_netif;
static char s_ip[16];
static wifi_hook_fn s_on_ip;
static wifi_hook_fn s_on_disc;
static wifi_hook_fn s_on_scan;

static esp_err_t ensure_nvs(void) {
    if (s_nvs) return ESP_OK;
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS 不可用: %s，不擦除", esp_err_to_name(err));
        return err;
    }
    s_nvs = true;
    return ESP_OK;
}

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)base;
    if (id == WIFI_EVENT_STA_START) {
        wifi_config_t cfg = {0};
        if (esp_wifi_get_config(WIFI_IF_STA, &cfg) == ESP_OK && cfg.sta.ssid[0] != '\0') {
            s_connecting = true;
            s_retries = 0;
            esp_wifi_connect();
            ESP_LOGI(TAG, "使用已保存的 SSID 连接");
        }
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "Wi-Fi 断开 reason=%u", event ? event->reason : 0);
        s_connected = false;
        s_ip[0] = '\0';
        if (s_reconnect) {
            s_reconnect = false;
            esp_wifi_connect();
            if (s_on_disc) s_on_disc();
            return;
        }
        if (s_connecting && s_retries < 2) {
            s_retries++;
            esp_wifi_connect();
        } else {
            s_connecting = false;
        }
        if (s_on_disc) s_on_disc();
    } else if (id == WIFI_EVENT_SCAN_DONE) {
        if (s_on_scan) s_on_scan();
    }
}

static void on_ip(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)base;
    if (id != IP_EVENT_STA_GOT_IP || !data) return;
    ip_event_got_ip_t *event = data;
    snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&event->ip_info.ip));
    s_connected = true;
    s_connecting = false;
    s_retries = 0;
    ESP_LOGI(TAG, "已获得 IP %s", s_ip);
    if (s_on_ip) s_on_ip();
}

esp_err_t wifi_stack_init(void) {
    if (s_started) return ESP_OK;
    esp_err_t err = ensure_nvs();
    if (err != ESP_OK) return err;
    if (!s_netif_ready) {
        err = esp_netif_init();
        if (err != ESP_OK) return err;
        s_netif_ready = true;
    }
    if (!s_loop_ready) {
        err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
        s_loop_ready = true;
    }
    if (!s_netif) {
        s_netif = esp_netif_create_default_wifi_sta();
        if (!s_netif) return ESP_ERR_NO_MEM;
    }
    if (!s_wifi_inited) {
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        err = esp_wifi_init(&cfg);
        if (err != ESP_OK) return err;
        s_wifi_inited = true;
        err = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL, NULL);
        if (err != ESP_OK) return err;
        err = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_ip, NULL, NULL);
        if (err != ESP_OK) return err;
    }
    err = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    if (err != ESP_OK) return err;
    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) return err;
    err = esp_wifi_start();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    s_started = true;
    ESP_LOGI(TAG, "Wi-Fi STA 已启动，不等待网络");
    return ESP_OK;
}

bool wifi_stack_ready(void) { return s_started; }

static void load_cfg(wifi_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    if (s_wifi_inited) esp_wifi_get_config(WIFI_IF_STA, cfg);
}

static esp_err_t store_cfg(wifi_config_t *cfg) {
    esp_err_t err = wifi_stack_init();
    if (err != ESP_OK) return err;
    return esp_wifi_set_config(WIFI_IF_STA, cfg);
}

esp_err_t wifi_connect_current(void) {
    esp_err_t err = wifi_stack_init();
    if (err != ESP_OK) return err;
    s_retries = 0;
    s_connecting = true;
    if (s_connected) {
        s_reconnect = true;
        return esp_wifi_disconnect();
    }
    return esp_wifi_connect();
}

esp_err_t wifi_connect_sta(const char *ssid, const char *pass) {
    if (!ssid || !ssid[0]) return ESP_ERR_INVALID_ARG;
    wifi_config_t cfg = {0};
    size_t sl = strnlen(ssid, sizeof(cfg.sta.ssid));
    if (sl >= sizeof(cfg.sta.ssid)) return ESP_ERR_INVALID_SIZE;
    memcpy(cfg.sta.ssid, ssid, sl);
    if (pass && pass[0]) {
        size_t pl = strnlen(pass, sizeof(cfg.sta.password));
        if (pl >= sizeof(cfg.sta.password)) return ESP_ERR_INVALID_SIZE;
        memcpy(cfg.sta.password, pass, pl);
        cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;
    }
    esp_err_t err = store_cfg(&cfg);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "保存 SSID 并连接（密码不写入日志）");
    return wifi_connect_current();
}

esp_err_t wifi_set_ssid_only(const char *ssid) {
    if (!ssid || !ssid[0]) return ESP_ERR_INVALID_ARG;
    wifi_config_t cfg;
    load_cfg(&cfg);
    memset(cfg.sta.ssid, 0, sizeof(cfg.sta.ssid));
    size_t sl = strnlen(ssid, sizeof(cfg.sta.ssid));
    if (sl >= sizeof(cfg.sta.ssid)) return ESP_ERR_INVALID_SIZE;
    memcpy(cfg.sta.ssid, ssid, sl);
    esp_err_t err = store_cfg(&cfg);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "SSID 已更新");
    return wifi_connect_current();
}

esp_err_t wifi_set_pass_only(const char *pass) {
    wifi_config_t cfg;
    load_cfg(&cfg);
    if (cfg.sta.ssid[0] == '\0') return ESP_ERR_INVALID_STATE;
    memset(cfg.sta.password, 0, sizeof(cfg.sta.password));
    if (pass && pass[0]) {
        size_t pl = strnlen(pass, sizeof(cfg.sta.password));
        if (pl >= sizeof(cfg.sta.password)) return ESP_ERR_INVALID_SIZE;
        memcpy(cfg.sta.password, pass, pl);
        cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;
    }
    esp_err_t err = store_cfg(&cfg);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "密码已更新（不回显）");
    return wifi_connect_current();
}

esp_err_t wifi_set_ssid_raw(const uint8_t *ssid, size_t len) {
    if (!ssid || len == 0) return ESP_ERR_INVALID_ARG;
    wifi_config_t cfg = {0};
    if (len >= sizeof(cfg.sta.ssid)) return ESP_ERR_INVALID_SIZE;
    memcpy(cfg.sta.ssid, ssid, len);
    cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;
    return store_cfg(&cfg);
}

esp_err_t wifi_set_pass_raw(const uint8_t *pass, size_t len) {
    wifi_config_t cfg;
    load_cfg(&cfg);
    if (len >= sizeof(cfg.sta.password)) return ESP_ERR_INVALID_SIZE;
    memset(cfg.sta.password, 0, sizeof(cfg.sta.password));
    if (pass && len) memcpy(cfg.sta.password, pass, len);
    cfg.sta.threshold.authmode = (pass && len) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    return store_cfg(&cfg);
}

esp_err_t wifi_disconnect_sta(void) {
    if (!s_started) return ESP_OK;
    s_connecting = false;
    s_reconnect = false;
    return esp_wifi_disconnect();
}

void wifi_clear_credentials(void) {
    wifi_config_t empty = {0};
    s_connecting = false;
    s_reconnect = false;
    s_connected = false;
    s_ip[0] = '\0';
    if (s_started) {
        esp_wifi_disconnect();
        esp_wifi_set_config(WIFI_IF_STA, &empty);
    }
    ESP_LOGI(TAG, "已清除 Wi-Fi 凭据");
}

esp_err_t wifi_scan_start(void) {
    esp_err_t err = wifi_stack_init();
    if (err != ESP_OK) return err;
    wifi_scan_config_t cfg = {0};
    return esp_wifi_scan_start(&cfg, false);
}

esp_err_t wifi_copy_scan(wifi_ap_record_t *records, uint16_t *count) {
    if (!records || !count) return ESP_ERR_INVALID_ARG;
    return esp_wifi_scan_get_ap_records(count, records);
}

void wifi_copy_ssid(char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = '\0';
    wifi_config_t cfg;
    load_cfg(&cfg);
    snprintf(out, n, "%s", (const char *)cfg.sta.ssid);
}

bool wifi_has_password(void) {
    wifi_config_t cfg;
    load_cfg(&cfg);
    return cfg.sta.password[0] != '\0';
}

bool wifi_has_ssid(void) {
    wifi_config_t cfg;
    load_cfg(&cfg);
    return cfg.sta.ssid[0] != '\0';
}

bool wifi_is_connected(void) { return s_connected; }

void wifi_copy_ip(char *out, size_t n) {
    if (!out || n == 0) return;
    snprintf(out, n, "%s", s_ip);
}

const char *wifi_state_text(void) {
    if (!s_started) return "未启动";
    if (s_connected) return "已连接";
    if (s_connecting) return "连接中";
    if (wifi_has_ssid()) return "未连通";
    return "未配网";
}

void wifi_set_hooks(wifi_hook_fn on_ip, wifi_hook_fn on_disc, wifi_hook_fn on_scan) {
    s_on_ip = on_ip;
    s_on_disc = on_disc;
    s_on_scan = on_scan;
}
