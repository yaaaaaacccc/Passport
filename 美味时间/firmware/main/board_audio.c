#include "board_audio.h"
#include "board_battery.h"
#include "board_pins.h"
#include "mw_sin.h"

#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "mw_audio";

#define SAMPLE_RATE 16000

static i2c_master_dev_handle_t s_es;
static i2s_chan_handle_t s_tx;
static QueueHandle_t s_sfx_q;
static volatile int s_alarm_active;
static int s_ready;

static esp_err_t es_write(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(s_es, buf, 2, 100);
}

/* Minimal ES8311 DAC-only setup for 16kHz 16-bit mono I2S slave (MCLK=256*fs=4.096MHz) */
static esp_err_t es8311_init_dac(void)
{
    static const uint8_t seq[][2] = {
        {0x00, 0x1F}, /* Reset */
        {0x00, 0x80}, /* Power on, slave mode */
        {0x01, 0x3F}, /* Enable MCLK/BCLK/DAC clocks */
        {0x02, 0x00}, /* Pre-divider = 1 */
        {0x03, 0x10}, /* Normal OSR */
        {0x04, 0x10}, /* DAC OSR */
        {0x05, 0x00}, /* Clock div */
        {0x06, 0x03}, /* BCLK div */
        {0x07, 0x00},
        {0x08, 0xFF}, /* LRCK div */
        {0x09, 0x0C}, /* SDP IN: 16-bit I2S */
        {0x0D, 0x01}, /* Power up analog & VMID */
        {0x0E, 0x02}, /* Enable analog PGA/ADC off, DAC bias on */
        {0x12, 0x00}, /* Power up DAC */
        {0x13, 0x10}, /* Enable HP/SPK driver */
        {0x31, 0x00}, /* Unmute DAC */
        {0x32, 0xBF}, /* Output volume (~75%) */
        {0x37, 0x08}, /* DAC ramp rate */
    };
    for (size_t i = 0; i < sizeof(seq) / sizeof(seq[0]); i++) {
        esp_err_t err = es_write(seq[i][0], seq[i][1]);
        if (err != ESP_OK) return err;
        if (i == 0) vTaskDelay(pdMS_TO_TICKS(15));
    }
    return ESP_OK;
}

static void play_tone(uint32_t freq_hz, uint32_t dur_ms, int amp)
{
    if (!s_ready || !s_tx) return;
    int16_t buf[256];
    uint32_t total = (SAMPLE_RATE * dur_ms) / 1000u;
    uint32_t phase = 0;
    uint32_t step = (freq_hz * 1024u * 64u) / SAMPLE_RATE;

    uint32_t written = 0;
    while (written < total) {
        uint32_t n = total - written;
        if (n > 256) n = 256;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t idx = written + i;
            /* Soft attack / decay envelope to avoid speaker pop */
            int env = 256;
            if (idx < 80) env = (int)((idx * 256u) / 80u);
            else if (total - idx < 240) env = (int)(((total - idx) * 256u) / 240u);
            int32_t s = mw_sin1024(phase >> 6);
            buf[i] = (int16_t)((s * amp * env) >> 18);
            phase += step;
        }
        size_t out_bytes = 0;
        i2s_channel_write(s_tx, buf, n * sizeof(int16_t), &out_bytes, pdMS_TO_TICKS(100));
        written += n;
    }
}

static void play_silence(uint32_t dur_ms)
{
    if (!s_ready || !s_tx) return;
    int16_t z[256];
    memset(z, 0, sizeof(z));
    uint32_t total = (SAMPLE_RATE * dur_ms) / 1000u;
    while (total > 0) {
        uint32_t n = total > 256 ? 256 : total;
        size_t out_bytes = 0;
        i2s_channel_write(s_tx, z, n * sizeof(int16_t), &out_bytes, pdMS_TO_TICKS(100));
        total -= n;
    }
}

static void audio_task(void *arg)
{
    (void)arg;
    mw_sound_t sfx;
    while (1) {
        if (xQueueReceive(s_sfx_q, &sfx, pdMS_TO_TICKS(80)) == pdTRUE) {
            switch (sfx) {
            case MW_SFX_TICK:
                play_tone(1480, 22, 9000);
                break;
            case MW_SFX_IGNITE:
                play_tone(523, 55, 11000);
                play_tone(659, 55, 11000);
                play_tone(784, 90, 12000);
                break;
            case MW_SFX_PAUSE:
                play_tone(440, 70, 9500);
                play_tone(330, 90, 9000);
                break;
            case MW_SFX_WARN:
                play_tone(880, 70, 12000);
                play_silence(50);
                play_tone(1046, 90, 12500);
                break;
            case MW_SFX_RESET:
                play_tone(392, 65, 9000);
                break;
            case MW_SFX_ALARM_STOP:
                play_tone(784, 55, 11000);
                play_tone(1046, 100, 11000);
                break;
            default:
                break;
            }
            play_silence(10);
        } else if (s_alarm_active) {
            /* Crisp double-chime kitchen bell loop; check s_alarm_active between notes */
            play_tone(1318, 90, 14000);
            if (!s_alarm_active) { play_silence(10); continue; }
            play_silence(55);
            if (!s_alarm_active) { play_silence(10); continue; }
            play_tone(1568, 120, 14000);
            for (int i = 0; i < 8 && s_alarm_active; i++) {
                play_silence(40);
            }
        }
    }
}

esp_err_t board_audio_init(void)
{
    if (s_ready) return ESP_OK;
    esp_err_t err = board_i2c_init();
    if (err != ESP_OK) return err;

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BOARD_I2C_ES8311_ADDR,
        .scl_speed_hz = 100000,
    };
    err = i2c_master_bus_add_device(board_i2c_bus(), &dev_cfg, &s_es);
    if (err != ESP_OK) return err;

    err = es8311_init_dac();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ES8311 init failed (%s), running muted", esp_err_to_name(err));
        i2c_master_bus_rm_device(s_es);
        s_es = NULL;
        return err;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(BOARD_I2S_PORT, I2S_ROLE_MASTER);
    err = i2s_new_channel(&chan_cfg, &s_tx, NULL);
    if (err != ESP_OK) return err;

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = BOARD_I2S_MCLK,
            .bclk = BOARD_I2S_BCLK,
            .ws   = BOARD_I2S_WS,
            .dout = BOARD_I2S_DOUT,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {false, false, false},
        },
    };
    err = i2s_channel_init_std_mode(s_tx, &std_cfg);
    if (err != ESP_OK) return err;
    err = i2s_channel_enable(s_tx);
    if (err != ESP_OK) return err;

    s_sfx_q = xQueueCreate(8, sizeof(mw_sound_t));
    s_ready = 1;
    xTaskCreate(audio_task, "mw_audio", 3072, NULL, 3, NULL);
    ESP_LOGI(TAG, "ES8311 audio synthesizer ready");
    return ESP_OK;
}

void board_audio_play_sfx(mw_sound_t sfx)
{
    if (!s_ready || !s_sfx_q || sfx == MW_SFX_NONE) return;
    xQueueSend(s_sfx_q, &sfx, 0);
}

void board_audio_set_alarm(int active)
{
    s_alarm_active = active ? 1 : 0;
}
