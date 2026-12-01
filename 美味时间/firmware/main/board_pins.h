#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* FoloToy AI Passport (ESP32-C3) verified pinout */
#define BOARD_LCD_W             240
#define BOARD_LCD_H             320
#define BOARD_LCD_MOSI          9
#define BOARD_LCD_SCLK          8
#define BOARD_LCD_CS            1
#define BOARD_LCD_DC            20
#define BOARD_LCD_RST           (-1)
#define BOARD_LCD_BL            21
#define BOARD_LCD_PCLK_HZ       (80 * 1000 * 1000)
#define BOARD_LCD_SPI_MODE      0
#define BOARD_LCD_INVERT        1

/* 3-button resistor ladder on GPIO0 / ADC1_CH0 (external 10k pull-up) */
#define BOARD_BTN_GPIO          0
#define BOARD_BTN_ADC_UNIT      ADC_UNIT_1
#define BOARD_BTN_ADC_CHANNEL   ADC_CHANNEL_0

/* Shared I2C0 bus: ES8311 (0x18) + CW2017 battery gauge (0x63) */
#define BOARD_I2C_PORT          I2C_NUM_0
#define BOARD_I2C_SDA           10
#define BOARD_I2C_SCL           7
#define BOARD_I2C_ES8311_ADDR   0x18
#define BOARD_I2C_CW2017_ADDR   0x63

/* ES8311 I2S0 audio interface */
#define BOARD_I2S_PORT          I2S_NUM_0
#define BOARD_I2S_MCLK          6
#define BOARD_I2S_BCLK          5
#define BOARD_I2S_WS            3
#define BOARD_I2S_DOUT          2
#define BOARD_I2S_DIN           4

#endif
