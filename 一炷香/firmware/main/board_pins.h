#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/*
 * FoloToy AI Passport 公开 BSP，ESP-IDF 5.5.3 文档与下列提交：
 * https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/components/bsp/include/bsp_pins.h
 * https://github.com/FoloToy/ai-passport/blob/e85197d56abe92c35a1cfb84fad85fba2545c9cc/components/bsp/src/bsp_display.c
 *
 * 引脚、SPI、反色、gap、按键窗口来自上述公开源，不是通用 ESP32-C3 开发板。
 * 本机还没有读过分区表，不能把镜像当成已经可以烧录。
 */

#define BOARD_LCD_W 240
#define BOARD_LCD_H 320
#define BOARD_LCD_MOSI 9
#define BOARD_LCD_SCLK 8
#define BOARD_LCD_CS 1
#define BOARD_LCD_DC 20
#define BOARD_LCD_RST (-1)
#define BOARD_LCD_BL 21
#define BOARD_LCD_PCLK_HZ (80 * 1000 * 1000)
#define BOARD_LCD_SPI_MODE 0
#define BOARD_LCD_INVERT 1

#define BOARD_BTN_GPIO 0
#define BOARD_BTN_ADC_UNIT ADC_UNIT_1
#define BOARD_BTN_ADC_CHANNEL ADC_CHANNEL_0

#endif
