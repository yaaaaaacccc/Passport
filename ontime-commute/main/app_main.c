#include "audio_beep.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "game_balance.h"
#include "game_ui.h"
#include "gold_bank.h"
#include "input_queue.h"
#include "serial_console.h"
#include "wifi_sta.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "ontime";

static int btn_id(bsp_btn_t btn) {
    if (btn == BSP_BTN_UP) return BTN_LEFT;
    if (btn == BSP_BTN_DOWN) return BTN_RIGHT;
    return BTN_OK;
}

static void on_button(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (ev == BSP_BTN_PRESS) input_push(btn_id(btn), 1);
    else if (ev == BSP_BTN_LONG) input_push(btn_id(btn), 2);
    else if (ev == BSP_BTN_RELEASE) input_push(btn_id(btn), 0);
}

static void audio_task(void *arg) {
    (void)arg;
    audio_beep_boot();
    vTaskDelete(NULL);
}

static void wifi_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(400));
    esp_err_t err = wifi_stack_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "Wi-Fi 未启动: %s，游戏继续", esp_err_to_name(err));
    vTaskDelete(NULL);
}

void app_main(void) {
    ESP_LOGI(TAG, "无尽公路");
    esp_err_t nvs = nvs_flash_init();
    bool nvs_ok = nvs == ESP_OK;
    if (!nvs_ok) {
        ESP_LOGE(TAG, "NVS 初始化失败: %s，不擦除，游戏继续", esp_err_to_name(nvs));
    }
    gold_bank_set_ready(nvs_ok);
    if (nvs_ok) gold_bank_load();
    input_queue_init();
    esp_err_t disp = bsp_display_init();
    if (disp != ESP_OK) {
        ESP_LOGE(TAG, "显示初始化失败: %s", esp_err_to_name(disp));
    } else {
        bsp_display_backlight(85);
        if (!bsp_lvgl_init()) {
            ESP_LOGE(TAG, "LVGL 初始化失败");
        } else {
            if (bsp_button_init(on_button, NULL) != ESP_OK) {
                ESP_LOGE(TAG, "按键初始化失败");
            }
            if (bsp_lvgl_lock(2000)) {
                ui_start();
                bsp_lvgl_unlock();
            }
            xTaskCreate(audio_task, "beep", 6144, NULL, 2, NULL);
        }
    }
    serial_console_start();
    if (nvs_ok) xTaskCreate(wifi_task, "wifi", 6144, NULL, 3, NULL);
}
