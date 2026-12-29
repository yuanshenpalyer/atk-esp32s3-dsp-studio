#include "bsp_sensors.h"
#include "bsp_i2c.h"
#include "board_pins.h"

#include <math.h>
#include <string.h>
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "bsp_sensors";

/* QMA6100P registers */
#define QMA_REG_CHIP_ID     0x00
#define QMA_REG_XOUTL       0x01
#define QMA_REG_RANGE       0x0F
#define QMA_REG_BW_ODR      0x10
#define QMA_REG_PM          0x11
#define QMA_REG_RESET       0x36

/* AP3216C registers */
#define AP_REG_SYS_CFG      0x00
#define AP_REG_IR_LOW       0x0A

static bool s_qma_ok = false;
static bool s_ap_ok  = false;
static bool s_adc_ok = false;
static adc_oneshot_unit_handle_t s_adc_handle = NULL;
static uint32_t s_last_ap_read_ms = 0;
static float s_pot_ema = 0.5f;
static float s_pitch_ema = 0.0f;
static float s_roll_ema  = 0.0f;
static bool  s_hand_near = false;

static bool init_qma6100p(void)
{
    uint8_t chip_id = 0;
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, QMA_REG_RESET, 0xB6);
    vTaskDelay(pdMS_TO_TICKS(5));
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, QMA_REG_RESET, 0x00);
    vTaskDelay(pdMS_TO_TICKS(10));

    if (bsp_i2c_read_byte(BOARD_QMA6100P_ADDR, QMA_REG_CHIP_ID, &chip_id) != ESP_OK || chip_id != 0x90) {
        ESP_LOGW(TAG, "QMA6100P not detected (id=0x%02X)", chip_id);
        return false;
    }

    /* Official ALIENTEK QMA6100P datasheet 6.3 init sequence */
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x11, 0x80);
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x11, 0x84);
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x4A, 0x20);
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x56, 0x01);
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x5F, 0x80);
    vTaskDelay(pdMS_TO_TICKS(2));
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, 0x5F, 0x00);
    vTaskDelay(pdMS_TO_TICKS(10));

    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, QMA_REG_RANGE, 0x04);  /* +/- 8G */
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, QMA_REG_BW_ODR, 0x00); /* 100 Hz */
    bsp_i2c_write_byte(BOARD_QMA6100P_ADDR, QMA_REG_PM, 0x84);     /* Active + 51.2kHz MCLK */

    ESP_LOGI(TAG, "QMA6100P initialized (id=0x%02X)", chip_id);
    return true;
}

static bool init_ap3216c(void)
{
    uint8_t cfg = 0;
    if (bsp_i2c_write_byte(BOARD_AP3216C_ADDR, AP_REG_SYS_CFG, 0x04) != ESP_OK) {
        ESP_LOGW(TAG, "AP3216C not detected at 0x%02X", BOARD_AP3216C_ADDR);
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(30));
    bsp_i2c_write_byte(BOARD_AP3216C_ADDR, AP_REG_SYS_CFG, 0x03); /* ALS + PS + IR */
    if (bsp_i2c_read_byte(BOARD_AP3216C_ADDR, AP_REG_SYS_CFG, &cfg) != ESP_OK || cfg != 0x03) {
        ESP_LOGW(TAG, "AP3216C verify failed (cfg=0x%02X)", cfg);
        return false;
    }
    ESP_LOGI(TAG, "AP3216C initialized (ALS+PS+IR active)");
    return true;
}

static bool init_adc_pot(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = BOARD_POT_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    if (adc_oneshot_new_unit(&unit_cfg, &s_adc_handle) != ESP_OK) {
        ESP_LOGW(TAG, "ADC1 oneshot init failed");
        return false;
    }
    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    if (adc_oneshot_config_channel(s_adc_handle, BOARD_POT_ADC_CHANNEL, &chan_cfg) != ESP_OK) {
        ESP_LOGW(TAG, "ADC1 channel 7 config failed");
        return false;
    }
    ESP_LOGI(TAG, "ADC1_CH7 (GPIO8 / RV1) initialized");
    return true;
}

esp_err_t bsp_sensors_init(void)
{
    s_qma_ok = init_qma6100p();
    s_ap_ok  = init_ap3216c();
    s_adc_ok = init_adc_pot();
    return ESP_OK;
}

void bsp_sensors_update(bsp_sensors_data_t *out, uint32_t now_ms)
{
    if (out == NULL) return;
    out->qma_ready = s_qma_ok;
    out->ap_ready  = s_ap_ok;
    out->adc_ready = s_adc_ok;

    /* 1. QMA6100P accelerometer (14-bit signed, +/-8G -> 1024 LSB/g) */
    if (s_qma_ok) {
        uint8_t raw[6] = {0};
        if (bsp_i2c_read_reg(BOARD_QMA6100P_ADDR, QMA_REG_XOUTL, raw, 6) == ESP_OK) {
            int16_t rx = (int16_t)(((uint16_t)raw[1] << 8) | raw[0]) >> 2;
            int16_t ry = (int16_t)(((uint16_t)raw[3] << 8) | raw[2]) >> 2;
            int16_t rz = (int16_t)(((uint16_t)raw[5] << 8) | raw[4]) >> 2;

            float ax = (float)rx / 1024.0f;
            float ay = (float)ry / 1024.0f;
            float az = (float)rz / 1024.0f;

            out->acc_x_g = ax;
            out->acc_y_g = ay;
            out->acc_z_g = az;

            float pitch = atan2f(ax, sqrtf(ay * ay + az * az)) * 57.29578f;
            float roll  = atan2f(ay, sqrtf(ax * ax + az * az)) * 57.29578f;

            /* Smooth tilt with EMA to avoid jitter in DSP cutoff modulation */
            s_pitch_ema = 0.78f * s_pitch_ema + 0.22f * pitch;
            s_roll_ema  = 0.78f * s_roll_ema  + 0.22f * roll;
            out->pitch_deg = s_pitch_ema;
            out->roll_deg  = s_roll_ema;
        }
    }

    /* 2. AP3216C requires >= 112.5 ms between conversions */
    if (s_ap_ok && (now_ms - s_last_ap_read_ms >= 130)) {
        s_last_ap_read_ms = now_ms;
        uint8_t buf[6] = {0};
        bool ok = true;
        for (int i = 0; i < 6; i++) {
            if (bsp_i2c_read_byte(BOARD_AP3216C_ADDR, (uint8_t)(AP_REG_IR_LOW + i), &buf[i]) != ESP_OK) {
                ok = false;
                break;
            }
        }
        if (ok) {
            out->ir_raw = (buf[0] & 0x80) ? 0 : (((uint16_t)buf[1] << 2) | (buf[0] & 0x03));
            out->als_lux_raw = ((uint16_t)buf[3] << 8) | buf[2];
            out->ps_proximity = (buf[4] & 0x40) ? 0 : (((uint16_t)(buf[5] & 0x3F) << 4) | (buf[4] & 0x0F));

            /* Schmitt-trigger hysteresis for hand wave / proximity detection */
            if (!s_hand_near && out->ps_proximity > 260) {
                s_hand_near = true;
            } else if (s_hand_near && out->ps_proximity < 140) {
                s_hand_near = false;
            }
            out->hand_near = s_hand_near;
        }
    }

    /* 3. Potentiometer RV1 on ADC1_CH7 (4x oversampling + EMA) */
    if (s_adc_ok && s_adc_handle != NULL) {
        int sum = 0;
        int valid = 0;
        for (int i = 0; i < 4; i++) {
            int sample = 0;
            if (adc_oneshot_read(s_adc_handle, BOARD_POT_ADC_CHANNEL, &sample) == ESP_OK) {
                sum += sample;
                valid++;
            }
        }
        if (valid > 0) {
            uint16_t avg = (uint16_t)(sum / valid);
            float norm = (float)avg / 4095.0f;
            s_pot_ema = 0.80f * s_pot_ema + 0.20f * norm;
            out->pot_raw  = avg;
            out->pot_norm = s_pot_ema;
        }
    }
}
