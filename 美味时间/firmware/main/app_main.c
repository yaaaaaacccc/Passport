#include "board_audio.h"
#include "board_battery.h"
#include "board_display.h"
#include "board_input.h"
#include "board_store.h"

#include "mw_config.h"
#include "mw_draw.h"
#include "mw_keys.h"
#include "mw_session.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "meiwei_shijian";
static uint16_t s_strip[MW_SCREEN_W * MW_STRIP_H];

static void present(const mw_view_t *view)
{
    for (int y = 0; y < MW_SCREEN_H; y += MW_STRIP_H) {
        int h = (y + MW_STRIP_H <= MW_SCREEN_H) ? MW_STRIP_H : (MW_SCREEN_H - y);
        mw_surf_t surf = {
            .px = s_strip,
            .stride = MW_SCREEN_W,
            .w = MW_SCREEN_W,
            .h = h,
            .y0 = y,
        };
        mw_draw_strip(&surf, view);
        ESP_ERROR_CHECK(board_flush(y, h, s_strip));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "美味时间 (FoloToy AI Passport Cooking Timer) booting...");

    ESP_ERROR_CHECK(board_display_init());
    board_backlight(80);

    if (board_keys_init() != ESP_OK) {
        ESP_LOGE(TAG, "3-button ADC init failed");
    }

    int batt_ok = (board_battery_init() == ESP_OK);
    int audio_ok = (board_audio_init() == ESP_OK);

    mw_keys_t keys;
    mw_session_t session;
    mw_keys_init(&keys);
    mw_session_init(&session);
    session.audio_on = audio_ok ? 1 : 0;

    uint8_t saved_preset = 0;
    uint16_t saved_custom = 300;
    if (board_store_load(&saved_preset, &saved_custom) == ESP_OK) {
        mw_session_restore(&session, saved_preset, saved_custom);
    }

    if (batt_ok) {
        int soc = board_battery_soc();
        if (soc >= 0) session.battery_pct = (int8_t)soc;
    }

    uint32_t now = board_millis();
    mw_session_sync(&session, now);

    ESP_LOGI(TAG, "Free heap: %u bytes, largest block: %u bytes",
             (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    uint32_t next_frame = now;
    uint32_t next_batt = now + 5000u;

    while (1) {
        now = board_millis();

        /* Poll 3-button ADC */
        mw_key_event_t ev[4];
        int n = mw_keys_sample(&keys, board_read_mv(), now, ev, 4);

        uint8_t prev_preset = session.preset_idx;
        uint16_t prev_custom = session.custom_sec;

        mw_session_tick(&session, now);
        for (int i = 0; i < n; i++) {
            mw_session_on_key(&session, ev[i]);
        }

        if (session.preset_idx != prev_preset || session.custom_sec != prev_custom) {
            board_store_save(session.preset_idx, session.custom_sec);
        }

        /* Only ring when timer finishes (00:00); stay silent during setup & countdown */
        (void)mw_session_take_sfx(&session);
        board_audio_set_alarm(session.screen == MW_SCR_FINISHED);

        /* Periodic CW2017 battery refresh (every 10s) */
        if (batt_ok && (int32_t)(now - next_batt) >= 0) {
            int soc = board_battery_soc();
            if (soc >= 0) session.battery_pct = (int8_t)soc;
            next_batt = now + 10000u;
        }

        /* Render frame at ~30 FPS */
        if ((int32_t)(now - next_frame) >= 0) {
            mw_view_t view;
            mw_session_view(&session, &view);
            present(&view);
            next_frame = now + MW_FRAME_MS;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
