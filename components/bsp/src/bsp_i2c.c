#include "bsp_i2c.h"
#include "board_pins.h"

#include <string.h>
#include "esp_idf_version.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
#include "driver/i2c_master.h"
#define USE_NEW_I2C_DRIVER 1
#else
#include "driver/i2c.h"
#define USE_NEW_I2C_DRIVER 0
#endif

static const char *TAG = "bsp_i2c";
static SemaphoreHandle_t s_i2c_mutex = NULL;

#if USE_NEW_I2C_DRIVER
static i2c_master_bus_handle_t s_bus_handle = NULL;

typedef struct {
    uint8_t addr;
    i2c_master_dev_handle_t handle;
} i2c_dev_slot_t;

#define MAX_I2C_DEVICES 8
static i2c_dev_slot_t s_devs[MAX_I2C_DEVICES];
static int s_dev_count = 0;

static i2c_master_dev_handle_t get_or_add_device(uint8_t dev_addr)
{
    for (int i = 0; i < s_dev_count; i++) {
        if (s_devs[i].addr == dev_addr) {
            return s_devs[i].handle;
        }
    }
    if (s_dev_count >= MAX_I2C_DEVICES || s_bus_handle == NULL) {
        return NULL;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = dev_addr,
        .scl_speed_hz = BOARD_I2C0_FREQ_HZ,
    };
    i2c_master_dev_handle_t dev_handle = NULL;
    if (i2c_master_bus_add_device(s_bus_handle, &dev_cfg, &dev_handle) != ESP_OK) {
        return NULL;
    }
    s_devs[s_dev_count].addr = dev_addr;
    s_devs[s_dev_count].handle = dev_handle;
    s_dev_count++;
    return dev_handle;
}
#endif

esp_err_t bsp_i2c_init(void)
{
    if (s_i2c_mutex != NULL) {
        return ESP_OK;
    }
    s_i2c_mutex = xSemaphoreCreateMutex();
    if (s_i2c_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

#if USE_NEW_I2C_DRIVER
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = BOARD_I2C0_SDA_GPIO,
        .scl_io_num = BOARD_I2C0_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2c_new_master_bus failed: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "I2C0 master bus initialized (new driver, SDA=%d SCL=%d)",
             BOARD_I2C0_SDA_GPIO, BOARD_I2C0_SCL_GPIO);
    return ESP_OK;
#else
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = BOARD_I2C0_SDA_GPIO,
        .scl_io_num = BOARD_I2C0_SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = BOARD_I2C0_FREQ_HZ,
    };
    esp_err_t err = i2c_param_config(I2C_NUM_0, &conf);
    if (err != ESP_OK) {
        return err;
    }
    err = i2c_driver_install(I2C_NUM_0, conf.mode, 0, 0, 0);
    if (err != ESP_OK) {
        return err;
    }
    ESP_LOGI(TAG, "I2C0 master initialized (legacy driver, SDA=%d SCL=%d)",
             BOARD_I2C0_SDA_GPIO, BOARD_I2C0_SCL_GPIO);
    return ESP_OK;
#endif
}

esp_err_t bsp_i2c_write_reg(uint8_t dev_addr, uint8_t reg_addr, const uint8_t *data, size_t len)
{
    if (s_i2c_mutex == NULL || len > 32) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t buf[33];
    buf[0] = reg_addr;
    if (len > 0 && data != NULL) {
        memcpy(&buf[1], data, len);
    }

    if (xSemaphoreTake(s_i2c_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t ret = ESP_FAIL;
#if USE_NEW_I2C_DRIVER
    i2c_master_dev_handle_t dev = get_or_add_device(dev_addr);
    if (dev != NULL) {
        ret = i2c_master_transmit(dev, buf, len + 1, 100);
    }
#else
    ret = i2c_master_write_to_device(I2C_NUM_0, dev_addr, buf, len + 1, pdMS_TO_TICKS(100));
#endif

    xSemaphoreGive(s_i2c_mutex);
    return ret;
}

esp_err_t bsp_i2c_write_byte(uint8_t dev_addr, uint8_t reg_addr, uint8_t val)
{
    return bsp_i2c_write_reg(dev_addr, reg_addr, &val, 1);
}

esp_err_t bsp_i2c_read_reg(uint8_t dev_addr, uint8_t reg_addr, uint8_t *data, size_t len)
{
    if (s_i2c_mutex == NULL || data == NULL || len == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (xSemaphoreTake(s_i2c_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t ret = ESP_FAIL;
#if USE_NEW_I2C_DRIVER
    i2c_master_dev_handle_t dev = get_or_add_device(dev_addr);
    if (dev != NULL) {
        ret = i2c_master_transmit_receive(dev, &reg_addr, 1, data, len, 100);
    }
#else
    ret = i2c_master_write_read_device(I2C_NUM_0, dev_addr, &reg_addr, 1, data, len, pdMS_TO_TICKS(100));
#endif

    xSemaphoreGive(s_i2c_mutex);
    return ret;
}

esp_err_t bsp_i2c_read_byte(uint8_t dev_addr, uint8_t reg_addr, uint8_t *val)
{
    return bsp_i2c_read_reg(dev_addr, reg_addr, val, 1);
}
