#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool     qma_ready;
    bool     ap_ready;
    bool     adc_ready;

    /* QMA6100P accelerometer */
    float    acc_x_g;
    float    acc_y_g;
    float    acc_z_g;
    float    pitch_deg;       /* -90 .. +90 */
    float    roll_deg;        /* -90 .. +90 */

    /* AP3216C ambient light & proximity */
    uint16_t als_lux_raw;
    uint16_t ps_proximity;    /* 0 .. 1023 */
    uint16_t ir_raw;
    bool     hand_near;       /* Hysteresis proximity trigger */

    /* RV1 potentiometer (GPIO8 / ADC1_CH7) */
    uint16_t pot_raw;         /* 0 .. 4095 */
    float    pot_norm;        /* 0.0 .. 1.0 smoothed */
} bsp_sensors_data_t;

esp_err_t bsp_sensors_init(void);
void      bsp_sensors_update(bsp_sensors_data_t *out, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
