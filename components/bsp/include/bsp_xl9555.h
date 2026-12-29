#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BSP_KEY_NONE = 0,
    BSP_KEY0_SHORT,
    BSP_KEY1_SHORT,
    BSP_KEY2_SHORT,
    BSP_KEY3_SHORT,
    BSP_KEY0_LONG,
    BSP_KEY1_LONG,
    BSP_KEY2_LONG,
    BSP_KEY3_LONG,
} bsp_key_event_t;

esp_err_t bsp_xl9555_init(void);
esp_err_t bsp_xl9555_pin_write(uint16_t pin_mask, int level);
int       bsp_xl9555_pin_read(uint16_t pin_mask);
uint16_t  bsp_xl9555_read_all_inputs(void);

/* Convenience hardware controls */
void bsp_led_init(void);
void bsp_led_set(bool on);
void bsp_led_toggle(void);
void bsp_spk_enable(bool enable);
void bsp_beep_set(bool on);
void bsp_beep_pulse_ms(uint32_t ms);

/**
 * @brief Poll debounced key events (call every ~20ms from input task).
 */
bsp_key_event_t bsp_keys_poll(uint32_t now_ms);

#ifdef __cplusplus
}
#endif
