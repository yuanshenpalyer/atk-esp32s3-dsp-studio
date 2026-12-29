#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Mount MicroSD card in SPI mode on shared SPI2_HOST (CS=GPIO2).
 * Non-blocking graceful failure when no card is inserted.
 */
esp_err_t bsp_sdcard_mount(void);
void      bsp_sdcard_unmount(void);
bool      bsp_sdcard_is_mounted(void);
bool      bsp_sdcard_get_space_mb(uint32_t *total_mb, uint32_t *free_mb);

#ifdef __cplusplus
}
#endif
