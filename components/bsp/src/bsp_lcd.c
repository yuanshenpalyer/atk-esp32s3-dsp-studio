#include "bsp_lcd.h"
#include "bsp_xl9555.h"
#include "board_pins.h"

#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "bsp_lcd";
static bool s_spi2_ready = false;
static spi_device_handle_t s_lcd_spi = NULL;

/* 240 * 24 lines * 2 bytes = 11,520 bytes internal DMA staging buffer (10 chunks per frame) */
#define LCD_DMA_LINES       24
#define LCD_DMA_CHUNK_BYTES (BOARD_LCD_WIDTH * LCD_DMA_LINES * sizeof(uint16_t))
static uint16_t *s_dma_buf = NULL;

static void lcd_pre_tx_cb(spi_transaction_t *t)
{
    int dc = (int)(intptr_t)t->user;
    gpio_set_level(BOARD_LCD_DC_GPIO, dc);
}

static esp_err_t lcd_send_cmd(uint8_t cmd)
{
    spi_transaction_t t = {
        .length = 8,
        .tx_buffer = &cmd,
        .user = (void *)0,
    };
    return spi_device_polling_transmit(s_lcd_spi, &t);
}

static esp_err_t lcd_send_data(const uint8_t *data, size_t len)
{
    if (len == 0) return ESP_OK;
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = data,
        .user = (void *)1,
    };
    return spi_device_polling_transmit(s_lcd_spi, &t);
}

static void lcd_send_cmd_data(uint8_t cmd, const uint8_t *data, size_t len)
{
    lcd_send_cmd(cmd);
    if (len > 0 && data != NULL) {
        lcd_send_data(data, len);
    }
}

esp_err_t bsp_spi2_init(void)
{
    if (s_spi2_ready) return ESP_OK;

    spi_bus_config_t buscfg = {
        .mosi_io_num = BOARD_SPI_MOSI_GPIO,
        .miso_io_num = BOARD_SPI_MISO_GPIO,
        .sclk_io_num = BOARD_SPI_SCK_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_DMA_CHUNK_BYTES + 64,
    };
    esp_err_t err = spi_bus_initialize(BOARD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_initialize(SPI2) failed: %s", esp_err_to_name(err));
        return err;
    }
    s_spi2_ready = true;
    ESP_LOGI(TAG, "SPI2 bus initialized (SCK=%d MOSI=%d MISO=%d)",
             BOARD_SPI_SCK_GPIO, BOARD_SPI_MOSI_GPIO, BOARD_SPI_MISO_GPIO);
    return ESP_OK;
}

esp_err_t bsp_lcd_init(void)
{
    esp_err_t err = bsp_spi2_init();
    if (err != ESP_OK) return err;

    /* Configure DC pin (GPIO40 via P5 jumper IO_SEL <-> LCD_DC) */
    gpio_config_t dc_cfg = {
        .pin_bit_mask = (1ULL << BOARD_LCD_DC_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&dc_cfg);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = BOARD_LCD_SPI_HZ,
        .mode = 0,
        .spics_io_num = BOARD_LCD_CS_GPIO,
        .queue_size = 7,
        .pre_cb = lcd_pre_tx_cb,
    };
    err = spi_bus_add_device(BOARD_SPI_HOST, &devcfg, &s_lcd_spi);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_add_device(LCD) failed: %s", esp_err_to_name(err));
        return err;
    }

    s_dma_buf = (uint16_t *)heap_caps_malloc(LCD_DMA_CHUNK_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (s_dma_buf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate internal DMA staging buffer");
        return ESP_ERR_NO_MEM;
    }

    /* Hardware reset ST7789 via XL9555 SLCD_RST_IO */
    bsp_xl9555_pin_write(XL9555_PIN_SLCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(50));
    bsp_xl9555_pin_write(XL9555_PIN_SLCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    /* ST7789V 1.3" 240x240 IPS Initialization Sequence (ALIENTEK ATK-MD0130) */
    lcd_send_cmd(0x11); /* Sleep Out */
    vTaskDelay(pdMS_TO_TICKS(120));

    const uint8_t madctl = 0x00; /* Portrait 240x240, RGB order (adjust to 0x70/0xC0 if rotated) */
    lcd_send_cmd_data(0x36, &madctl, 1);

    const uint8_t colmod = 0x55; /* 16-bit RGB565 */
    lcd_send_cmd_data(0x3A, &colmod, 1);

    const uint8_t porch[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
    lcd_send_cmd_data(0xB2, porch, sizeof(porch));

    const uint8_t gctrl = 0x35;
    lcd_send_cmd_data(0xB7, &gctrl, 1);

    const uint8_t vcoms = 0x19;
    lcd_send_cmd_data(0xBB, &vcoms, 1);

    const uint8_t lcmctrl = 0x2C;
    lcd_send_cmd_data(0xC0, &lcmctrl, 1);

    const uint8_t vdvvrhen = 0x01;
    lcd_send_cmd_data(0xC2, &vdvvrhen, 1);

    const uint8_t vrhs = 0x12;
    lcd_send_cmd_data(0xC3, &vrhs, 1);

    const uint8_t vdvs = 0x20;
    lcd_send_cmd_data(0xC4, &vdvs, 1);

    const uint8_t frctrl2 = 0x0F; /* 60 Hz */
    lcd_send_cmd_data(0xC6, &frctrl2, 1);

    const uint8_t pwctrl1[] = {0xA4, 0xA1};
    lcd_send_cmd_data(0xD0, pwctrl1, sizeof(pwctrl1));

    const uint8_t pvgam[] = {
        0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F,
        0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23
    };
    lcd_send_cmd_data(0xE0, pvgam, sizeof(pvgam));

    const uint8_t nvgam[] = {
        0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F,
        0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23
    };
    lcd_send_cmd_data(0xE1, nvgam, sizeof(nvgam));

    lcd_send_cmd(0x21); /* Display Inversion ON (required for 1.3" IPS ST7789) */
    lcd_send_cmd(0x29); /* Display ON */

    /* Clear screen to black before enabling backlight */
    memset(s_dma_buf, 0, LCD_DMA_CHUNK_BYTES);
    uint8_t caset[4] = {0, 0, 0, BOARD_LCD_WIDTH - 1};
    uint8_t raset[4] = {0, 0, 0, BOARD_LCD_HEIGHT - 1};
    lcd_send_cmd_data(0x2A, caset, 4);
    lcd_send_cmd_data(0x2B, raset, 4);
    lcd_send_cmd(0x2C);
    for (int y = 0; y < BOARD_LCD_HEIGHT; y += LCD_DMA_LINES) {
        lcd_send_data((const uint8_t *)s_dma_buf, LCD_DMA_CHUNK_BYTES);
    }

    bsp_lcd_backlight(true);
    ESP_LOGI(TAG, "ST7789 240x240 IPS LCD initialized (%d MHz SPI)", BOARD_LCD_SPI_HZ / 1000000);
    return ESP_OK;
}

void bsp_lcd_backlight(bool on)
{
    bsp_xl9555_pin_write(XL9555_PIN_SLCD_PWR, on ? 1 : 0);
}

esp_err_t bsp_lcd_flush_framebuffer(const uint16_t *fb_be_rgb565)
{
    if (s_lcd_spi == NULL || s_dma_buf == NULL || fb_be_rgb565 == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Acquire bus briefly per frame so SD card SPI transactions stay atomic */
    esp_err_t err = spi_device_acquire_bus(s_lcd_spi, portMAX_DELAY);
    if (err != ESP_OK) return err;

    const uint8_t caset[4] = {0, 0, (BOARD_LCD_WIDTH - 1) >> 8, (BOARD_LCD_WIDTH - 1) & 0xFF};
    const uint8_t raset[4] = {0, 0, (BOARD_LCD_HEIGHT - 1) >> 8, (BOARD_LCD_HEIGHT - 1) & 0xFF};
    lcd_send_cmd_data(0x2A, caset, 4);
    lcd_send_cmd_data(0x2B, raset, 4);
    lcd_send_cmd(0x2C);

    for (int y = 0; y < BOARD_LCD_HEIGHT; y += LCD_DMA_LINES) {
        int lines = (y + LCD_DMA_LINES <= BOARD_LCD_HEIGHT) ? LCD_DMA_LINES : (BOARD_LCD_HEIGHT - y);
        size_t chunk_bytes = (size_t)lines * BOARD_LCD_WIDTH * sizeof(uint16_t);
        memcpy(s_dma_buf, &fb_be_rgb565[y * BOARD_LCD_WIDTH], chunk_bytes);

        spi_transaction_t t = {
            .length = chunk_bytes * 8,
            .tx_buffer = s_dma_buf,
            .user = (void *)1,
        };
        err = spi_device_transmit(s_lcd_spi, &t);
        if (err != ESP_OK) break;
    }

    spi_device_release_bus(s_lcd_spi);
    return err;
}
