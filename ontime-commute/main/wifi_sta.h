#pragma once

#include "esp_err.h"
#include "esp_wifi_types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*wifi_hook_fn)(void);

esp_err_t wifi_stack_init(void);
bool wifi_stack_ready(void);
esp_err_t wifi_connect_sta(const char *ssid, const char *pass);
esp_err_t wifi_set_ssid_only(const char *ssid);
esp_err_t wifi_set_pass_only(const char *pass);
esp_err_t wifi_set_ssid_raw(const uint8_t *ssid, size_t len);
esp_err_t wifi_set_pass_raw(const uint8_t *pass, size_t len);
esp_err_t wifi_connect_current(void);
esp_err_t wifi_disconnect_sta(void);
void wifi_clear_credentials(void);
esp_err_t wifi_scan_start(void);
esp_err_t wifi_copy_scan(wifi_ap_record_t *records, uint16_t *count);

void wifi_copy_ssid(char *out, size_t n);
bool wifi_has_password(void);
bool wifi_has_ssid(void);
bool wifi_is_connected(void);
void wifi_copy_ip(char *out, size_t n);
const char *wifi_state_text(void);

void wifi_set_hooks(wifi_hook_fn on_ip, wifi_hook_fn on_disc, wifi_hook_fn on_scan);
