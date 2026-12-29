#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize shared SPI2 bus (used by ST7789 LCD and TF Card).
 */
esp_err_t bsp_spi2_init(void);

/**
 * @brief Initialize ALIENTEK 1.3" 240x240 IPS ST7789 SPI LCD.
 */
esp_err_t bsp_lcd_init(void);

/**
 * @brief Turn LCD backlight ON/OFF via XL9555 SLCD_PWR_IO.
 */
void bsp_lcd_backlight(bool on);

/**
 * @brief Flush a full 240x240 RGB565 (big-endian byte-swapped) framebuffer via DMA.
 * Automatically uses chunked internal DMA staging buffer if fb is in PSRAM.
 */
esp_err_t bsp_lcd_flush_framebuffer(const uint16_t *fb_be_rgb565);

/**
 * @brief Convert standard host RGB565 to ST7789 SPI big-endian RGB565.
 */
static inline uint16_t lcd_rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t c = (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
    return (uint16_t)((c >> 8) | (c << 8));
}

#ifdef __cplusplus
}
#endif
