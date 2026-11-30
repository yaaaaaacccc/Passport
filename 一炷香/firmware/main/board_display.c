#include "board_display.h"

#include "board_pins.h"

#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "yzx_config.h"

static const char *TAG = "yzx_lcd";

static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_io;
static SemaphoreHandle_t s_flush_done;
static int s_bl_ready;
static uint16_t s_dma[BOARD_LCD_W * YZX_STRIP_H];

/*
 * ST7789P3 厂商初始化表。
 * 来自 FoloToy AI Passport BSP（MIT，Copyright (c) 2026 FoloToy）：
 * https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/components/bsp/src/bsp_display.c
 * 不是通用 ST7789 默认值。SLPOUT / COLMOD / INVON / DISPON / MADCTL 交给 esp_lcd。
 */
typedef struct {
    uint8_t cmd;
    uint8_t data[16];
    uint8_t len;
    uint16_t delay_ms;
} board_init_cmd_t;

static const board_init_cmd_t ST7789P3_CMDS[] = {
    {0xB2, {0x05, 0x05, 0x00, 0x33, 0x33}, 5, 0},
    {0xB7, {0x35}, 1, 0},
    {0xBB, {0x21}, 1, 0},
    {0xC0, {0x2C}, 1, 0},
    {0xC2, {0x01}, 1, 0},
    {0xC3, {0x0B}, 1, 0},
    {0xC4, {0x20}, 1, 0},
    {0xC6, {0x0F}, 1, 0},
    {0xD0, {0xA7, 0xA1}, 2, 0},
    {0xD0, {0xA4, 0xA1}, 2, 0},
    {0xD6, {0xA1}, 1, 0},
    {0xE0, {0xD0, 0x04, 0x08, 0x0A, 0x09, 0x05, 0x2D, 0x43, 0x49, 0x09, 0x16, 0x15, 0x26, 0x2B}, 14, 0},
    {0xE1, {0xD0, 0x03, 0x09, 0x0A, 0x0A, 0x06, 0x2E, 0x44, 0x40, 0x3A, 0x15, 0x15, 0x26, 0x2A}, 14, 10},
};

static bool IRAM_ATTR flush_done(esp_lcd_panel_io_handle_t io,
                                 esp_lcd_panel_io_event_data_t *edata, void *user)
{
    (void)io;
    (void)edata;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)user, &woken);
    return woken == pdTRUE;
}

static esp_err_t backlight_init(void)
{
    if (BOARD_LCD_BL < 0) {
        return ESP_OK;
    }
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) {
        return err;
    }
    ledc_channel_config_t channel = {
        .gpio_num = BOARD_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    err = ledc_channel_config(&channel);
    if (err != ESP_OK) {
        return err;
    }
    s_bl_ready = 1;
    return ESP_OK;
}

esp_err_t board_display_init(void)
{
    if (s_panel) {
        return ESP_OK;
    }
    s_flush_done = xSemaphoreCreateBinary();
    if (!s_flush_done) {
        return ESP_ERR_NO_MEM;
    }

    spi_bus_config_t bus = {
        .mosi_io_num = BOARD_LCD_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = BOARD_LCD_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = BOARD_LCD_W * YZX_STRIP_H * (int)sizeof(uint16_t),
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SPI 初始化失败 %s", esp_err_to_name(err));
        return err;
    }

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = BOARD_LCD_CS,
        .dc_gpio_num = BOARD_LCD_DC,
        .spi_mode = BOARD_LCD_SPI_MODE,
        .pclk_hz = BOARD_LCD_PCLK_HZ,
        .trans_queue_depth = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = flush_done,
        .user_ctx = s_flush_done,
    };
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &s_io);
    if (err != ESP_OK) {
        return err;
    }

    esp_lcd_panel_dev_config_t dev = {
        .reset_gpio_num = BOARD_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    err = esp_lcd_new_panel_st7789(s_io, &dev, &s_panel);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_lcd_panel_reset(s_panel);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_lcd_panel_init(s_panel);
    if (err != ESP_OK) {
        return err;
    }
    for (size_t i = 0; i < sizeof(ST7789P3_CMDS) / sizeof(ST7789P3_CMDS[0]); i++) {
        const board_init_cmd_t *cmd = &ST7789P3_CMDS[i];
        err = esp_lcd_panel_io_tx_param(s_io, cmd->cmd, cmd->data, cmd->len);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "厂商命令 0x%02X 失败", cmd->cmd);
            return err;
        }
        if (cmd->delay_ms) {
            vTaskDelay(pdMS_TO_TICKS(cmd->delay_ms));
        }
    }
    err = esp_lcd_panel_invert_color(s_panel, BOARD_LCD_INVERT);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_lcd_panel_mirror(s_panel, false, false);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_lcd_panel_set_gap(s_panel, 0, 0);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_lcd_panel_disp_on_off(s_panel, true);
    if (err != ESP_OK) {
        return err;
    }
    err = backlight_init();
    if (err != ESP_OK) {
        return err;
    }
    ESP_LOGI(TAG, "ST7789P3 %dx%d SPI2 %d Hz mode %d invert %d gap 0,0 mirror off",
             BOARD_LCD_W, BOARD_LCD_H, BOARD_LCD_PCLK_HZ, BOARD_LCD_SPI_MODE, BOARD_LCD_INVERT);
    return ESP_OK;
}

void board_backlight(int percent)
{
    if (!s_bl_ready) {
        return;
    }
    if (percent < 0) {
        percent = 0;
    }
    if (percent > 100) {
        percent = 100;
    }
    uint32_t max_duty = (1u << 10) - 1u;
    uint32_t duty = max_duty * (uint32_t)percent / 100u;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

esp_err_t board_flush(int y, int h, const uint16_t *logical565)
{
    int n = BOARD_LCD_W * h;
    for (int i = 0; i < n; i++) {
        uint16_t pixel = logical565[i];
        s_dma[i] = (uint16_t)((pixel << 8) | (pixel >> 8));
    }
    esp_err_t err = esp_lcd_panel_draw_bitmap(s_panel, 0, y, BOARD_LCD_W, y + h, s_dma);
    if (err != ESP_OK) {
        return err;
    }
    if (xSemaphoreTake(s_flush_done, pdMS_TO_TICKS(200)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}
