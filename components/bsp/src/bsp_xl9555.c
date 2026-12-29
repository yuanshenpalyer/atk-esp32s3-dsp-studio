#include "bsp_xl9555.h"
#include "bsp_i2c.h"
#include "board_pins.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define XL9555_REG_INPUT0   0x00
#define XL9555_REG_INPUT1   0x01
#define XL9555_REG_OUTPUT0  0x02
#define XL9555_REG_OUTPUT1  0x03
#define XL9555_REG_POL0     0x04
#define XL9555_REG_POL1     0x05
#define XL9555_REG_CFG0     0x06
#define XL9555_REG_CFG1     0x07

static const char *TAG = "bsp_xl9555";
static uint16_t s_output_shadow = 0xFFFF;
static bool s_led_state = false;

esp_err_t bsp_xl9555_init(void)
{
    uint8_t dummy[2] = {0};
    esp_err_t err = bsp_i2c_read_reg(BOARD_XL9555_ADDR, XL9555_REG_INPUT0, dummy, 2);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "XL9555 not responding at 0x%02X: %s", BOARD_XL9555_ADDR, esp_err_to_name(err));
        return err;
    }

    /* Default safe outputs: BEEP=1 (OFF), SPK_EN=1 (OFF), SLCD_RST=1, SLCD_PWR=0 */
    s_output_shadow = 0xFFFFU & ~XL9555_PIN_SLCD_PWR;
    uint8_t out_bytes[2] = {
        (uint8_t)(s_output_shadow & 0xFF),
        (uint8_t)((s_output_shadow >> 8) & 0xFF)
    };
    err = bsp_i2c_write_reg(BOARD_XL9555_ADDR, XL9555_REG_OUTPUT0, out_bytes, 2);
    if (err != ESP_OK) return err;

    /* Configure pin directions: P00, P01, P14..P17 as inputs; rest as outputs */
    uint8_t cfg_bytes[2] = {
        (uint8_t)(XL9555_DIR_CONFIG & 0xFF),
        (uint8_t)((XL9555_DIR_CONFIG >> 8) & 0xFF)
    };
    err = bsp_i2c_write_reg(BOARD_XL9555_ADDR, XL9555_REG_CFG0, cfg_bytes, 2);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "XL9555 initialized (dir=0x%04X)", XL9555_DIR_CONFIG);
    }
    return err;
}

esp_err_t bsp_xl9555_pin_write(uint16_t pin_mask, int level)
{
    if (level) {
        s_output_shadow |= pin_mask;
    } else {
        s_output_shadow &= ~pin_mask;
    }
    uint8_t out_bytes[2] = {
        (uint8_t)(s_output_shadow & 0xFF),
        (uint8_t)((s_output_shadow >> 8) & 0xFF)
    };
    return bsp_i2c_write_reg(BOARD_XL9555_ADDR, XL9555_REG_OUTPUT0, out_bytes, 2);
}

uint16_t bsp_xl9555_read_all_inputs(void)
{
    uint8_t in_bytes[2] = {0xFF, 0xFF};
    if (bsp_i2c_read_reg(BOARD_XL9555_ADDR, XL9555_REG_INPUT0, in_bytes, 2) != ESP_OK) {
        return 0xFFFF;
    }
    return ((uint16_t)in_bytes[1] << 8) | in_bytes[0];
}

int bsp_xl9555_pin_read(uint16_t pin_mask)
{
    return (bsp_xl9555_read_all_inputs() & pin_mask) ? 1 : 0;
}

void bsp_led_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BOARD_LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    bsp_led_set(false);
}

void bsp_led_set(bool on)
{
    s_led_state = on;
    gpio_set_level(BOARD_LED_GPIO, on ? 0 : 1); /* Active LOW */
}

void bsp_led_toggle(void)
{
    bsp_led_set(!s_led_state);
}

void bsp_spk_enable(bool enable)
{
    /* SPK_EN_IO is active LOW on ALIENTEK DNESP32S3 */
    bsp_xl9555_pin_write(XL9555_PIN_SPK_EN, enable ? 0 : 1);
}

void bsp_beep_set(bool on)
{
    /* BEEP_IO is active LOW on ALIENTEK DNESP32S3 */
    bsp_xl9555_pin_write(XL9555_PIN_BEEP, on ? 0 : 1);
}

void bsp_beep_pulse_ms(uint32_t ms)
{
    bsp_beep_set(true);
    vTaskDelay(pdMS_TO_TICKS(ms));
    bsp_beep_set(false);
}

/* 4-key state machine supporting short press (on release) and long press (>650ms) */
typedef struct {
    bool     pressed;
    bool     long_fired;
    uint32_t press_start_ms;
} key_fsm_t;

static key_fsm_t s_key_fsm[4] = {0};

bsp_key_event_t bsp_keys_poll(uint32_t now_ms)
{
    static const uint16_t key_masks[4] = {
        XL9555_PIN_KEY0, XL9555_PIN_KEY1, XL9555_PIN_KEY2, XL9555_PIN_KEY3
    };
    static const bsp_key_event_t short_ev[4] = {
        BSP_KEY0_SHORT, BSP_KEY1_SHORT, BSP_KEY2_SHORT, BSP_KEY3_SHORT
    };
    static const bsp_key_event_t long_ev[4] = {
        BSP_KEY0_LONG, BSP_KEY1_LONG, BSP_KEY2_LONG, BSP_KEY3_LONG
    };

    uint16_t raw = bsp_xl9555_read_all_inputs();
    bsp_key_event_t evt = BSP_KEY_NONE;

    for (int i = 0; i < 4; i++) {
        bool is_down = ((raw & key_masks[i]) == 0); /* Active LOW */
        key_fsm_t *k = &s_key_fsm[i];

        if (is_down && !k->pressed) {
            k->pressed = true;
            k->long_fired = false;
            k->press_start_ms = now_ms;
        } else if (is_down && k->pressed) {
            if (!k->long_fired && (now_ms - k->press_start_ms) >= 650) {
                k->long_fired = true;
                evt = long_ev[i];
            }
        } else if (!is_down && k->pressed) {
            k->pressed = false;
            if (!k->long_fired && (now_ms - k->press_start_ms) >= 35) {
                evt = short_ev[i];
            }
        }
    }
    return evt;
}
