#include "board_input.h"

#include "board_pins.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "yzx_key";

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static int s_ready;

esp_err_t board_keys_init(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = BOARD_BTN_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &s_adc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC unit 失败 %s", esp_err_to_name(err));
        return err;
    }
    adc_oneshot_chan_cfg_t chan = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_oneshot_config_channel(s_adc, BOARD_BTN_ADC_CHANNEL, &chan);
    if (err != ESP_OK) {
        return err;
    }

    adc_cali_curve_fitting_config_t cal = {
        .unit_id = BOARD_BTN_ADC_UNIT,
        .chan = BOARD_BTN_ADC_CHANNEL,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    err = adc_cali_create_scheme_curve_fitting(&cal, &s_cali);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC 校准失败 %s，按键停用，避免把原始值当成 0mV 的 UP", esp_err_to_name(err));
        s_cali = 0;
        return err;
    }
    s_ready = 1;
    ESP_LOGI(TAG, "三键 ADC GPIO%d 衰减 12dB，窗口与官方 BSP 相同，外部 10k 上拉", BOARD_BTN_GPIO);
    return ESP_OK;
}

int board_read_mv(void)
{
    if (!s_ready || !s_adc || !s_cali) {
        return -1;
    }
    int raw = 0;
    if (adc_oneshot_read(s_adc, BOARD_BTN_ADC_CHANNEL, &raw) != ESP_OK) {
        return -1;
    }
    int mv = 0;
    if (adc_cali_raw_to_voltage(s_cali, raw, &mv) != ESP_OK) {
        return -1;
    }
    return mv;
}

uint32_t board_millis(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}
