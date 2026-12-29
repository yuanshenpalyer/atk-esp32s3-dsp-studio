#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize thread-safe shared I2C0 master bus (GPIO41 SDA, GPIO42 SCL).
 * Supports both ESP-IDF >= 5.2 (driver/i2c_master.h) and 5.0/5.1 (driver/i2c.h).
 */
esp_err_t bsp_i2c_init(void);

esp_err_t bsp_i2c_write_reg(uint8_t dev_addr, uint8_t reg_addr, const uint8_t *data, size_t len);
esp_err_t bsp_i2c_write_byte(uint8_t dev_addr, uint8_t reg_addr, uint8_t val);
esp_err_t bsp_i2c_read_reg(uint8_t dev_addr, uint8_t reg_addr, uint8_t *data, size_t len);
esp_err_t bsp_i2c_read_byte(uint8_t dev_addr, uint8_t reg_addr, uint8_t *val);

#ifdef __cplusplus
}
#endif
