#include "board_battery.h"
#include "board_pins.h"

#include "esp_log.h"

static const char *TAG = "mw_batt";

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_cw;

esp_err_t board_i2c_init(void)
{
    if (s_bus) return ESP_OK;
    i2c_master_bus_config_t cfg = {
        .i2c_port = BOARD_I2C_PORT,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "I2C init failed: %s", esp_err_to_name(err));
        s_bus = NULL;
    }
    return err;
}

i2c_master_bus_handle_t board_i2c_bus(void)
{
    return s_bus;
}

esp_err_t board_battery_init(void)
{
    if (s_cw) return ESP_OK;
    esp_err_t err = board_i2c_init();
    if (err != ESP_OK) return err;

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BOARD_I2C_CW2017_ADDR,
        .scl_speed_hz = 100000,
    };
    err = i2c_master_bus_add_device(s_bus, &dev_cfg, &s_cw);
    if (err != ESP_OK) return err;

    /* Probe CW2017 VERSION register (0x00) */
    uint8_t reg = 0x00;
    uint8_t ver = 0;
    err = i2c_master_transmit_receive(s_cw, &reg, 1, &ver, 1, 100);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "CW2017 not responding (%s)", esp_err_to_name(err));
        i2c_master_bus_rm_device(s_cw);
        s_cw = NULL;
        return err;
    }
    ESP_LOGI(TAG, "CW2017 ready (ver=0x%02X)", ver);
    return ESP_OK;
}

int board_battery_soc(void)
{
    if (!s_cw) return -1;
    uint8_t reg = 0x04; /* SOC_H */
    uint8_t soc = 0;
    if (i2c_master_transmit_receive(s_cw, &reg, 1, &soc, 1, 100) != ESP_OK) {
        return -1;
    }
    if (soc > 100) soc = 100;
    return (int)soc;
}
