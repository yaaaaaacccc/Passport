#include "board_display.h"
#include "board_input.h"
#include "board_store.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "yzx_bg_asset.h"
#include "yzx_config.h"
#include "yzx_draw.h"
#include "yzx_keys.h"
#include "yzx_session.h"

#include <string.h>

static const char *TAG = "yizhuxiang";
static uint16_t s_strip[YZX_SCREEN_W * YZX_STRIP_H];

static void present(const yzx_view_t *view)
{
    const uint16_t *bg = view->phase == YZX_BURNED ? yzx_bg_burned : yzx_bg_desk;
    for (int y = 0; y < YZX_SCREEN_H; y += YZX_STRIP_H) {
        memcpy(s_strip, bg + y * YZX_SCREEN_W, sizeof s_strip);
        yzx_surf_t surf = {
            .px = s_strip,
            .stride = YZX_SCREEN_W,
            .w = YZX_SCREEN_W,
            .h = YZX_STRIP_H,
            .y0 = y,
        };
        yzx_draw_dynamic(&surf, view);
        ESP_ERROR_CHECK(board_flush(y, YZX_STRIP_H, s_strip));
    }
}

static int display_seconds(const yzx_view_t *view)
{
    if (view->phase == YZX_BURNED) {
        return -1;
    }
    return (int)((view->remaining_ms + 999u) / 1000u);
}

void app_main(void)
{
    ESP_LOGI(TAG, "一炷香启动。候选分区未做现场核实，本程序不会擦除或烧录。");
    ESP_ERROR_CHECK(board_display_init());
    board_backlight(75);
    if (board_keys_init() != ESP_OK) {
        ESP_LOGE(TAG, "按键不可用，画面仍会显示");
    }

    yzx_keys_t keys;
    yzx_session_t session;
    yzx_keys_init(&keys);
    yzx_session_init(&session);
    uint8_t saved_minutes = 0;
    if (board_store_load(&saved_minutes) == ESP_OK) {
        yzx_session_set_minutes(&session, saved_minutes);
    }
    uint32_t now = board_millis();
    yzx_session_sync(&session, now);

    ESP_LOGI(TAG, "free heap %u largest %u",
             (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    yzx_phase_t shown = (yzx_phase_t)255;
    int shown_sec = -2;
    uint32_t next_frame = now;

    while (1) {
        now = board_millis();
        yzx_key_event_t ev[4];
        int n = yzx_keys_sample(&keys, board_read_mv(), now, ev, 4);
        if (n > 4) {
            n = 4;
        }
        yzx_session_tick(&session, now);
        uint8_t minutes_before = session.minutes;
        for (int i = 0; i < n; i++) {
            yzx_session_on_key(&session, ev[i]);
        }
        if (n > 0 && session.minutes != minutes_before) {
            if (board_store_save(session.minutes) != ESP_OK) {
                ESP_LOGW(TAG, "上次时长没有写入");
            }
        }

        yzx_view_t view;
        yzx_session_view(&session, &view);
        int moving = view.phase == YZX_BURNING || view.phase == YZX_IGNITING ||
                     view.phase == YZX_RELIGHT ||
                     (view.phase == YZX_PAUSED && view.fade_ms < YZX_PAUSE_FADE_MS) ||
                     (view.phase == YZX_BURNED && view.fade_ms < YZX_BURNOUT_SMOKE_MS);
        int sec = display_seconds(&view);
        int changed = view.phase != shown || sec != shown_sec;
        int due = (int32_t)(now - next_frame) >= 0;
        if (changed || (moving && due)) {
            present(&view);
            shown = view.phase;
            shown_sec = sec;
            next_frame = now + YZX_FRAME_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
