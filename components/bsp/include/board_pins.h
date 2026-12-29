#pragma once

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "hal/adc_types.h"

/**
 * @file board_pins.h
 * @brief Hardware pin definitions for ALIENTEK ATK-DNESP32S3 (N16R8)
 *
 * Verified against ALIENTEK ESP32-S3 IDF Guide V1.6 schematics:
 *  - P5 jumper: connect IO_SEL <-> LCD_DC so GPIO40 drives ST7789 DC (WR).
 *  - P3 jumper: connect AIN <-> RV1 so GPIO8 (ADC1_CH7) reads trimmer RV1.
 */

/* Status LED (active low) */
#define BOARD_LED_GPIO          GPIO_NUM_1

/* Shared I2C0 Bus (XL9555, ES8388, QMA6100P, AP3216C) */
#define BOARD_I2C0_SDA_GPIO     GPIO_NUM_41
#define BOARD_I2C0_SCL_GPIO     GPIO_NUM_42
#define BOARD_I2C0_FREQ_HZ      400000

/* I2C 7-bit Slave Addresses */
#define BOARD_XL9555_ADDR       0x20
#define BOARD_ES8388_ADDR       0x10
#define BOARD_QMA6100P_ADDR     0x12
#define BOARD_AP3216C_ADDR      0x1E

/* XL9555 16-bit IO Expander Pin Masks (Port0 = bits 0..7, Port1 = bits 8..15) */
#define XL9555_PIN_AP_INT       (1U << 0)   /* P00: AP3216C INT (Input) */
#define XL9555_PIN_QMA_INT      (1U << 1)   /* P01: QMA6100P INT (Input) */
#define XL9555_PIN_SPK_EN       (1U << 2)   /* P02: Speaker Amp Enable (Output, active LOW) */
#define XL9555_PIN_BEEP         (1U << 3)   /* P03: Buzzer (Output, active LOW) */
#define XL9555_PIN_OV_PWDN      (1U << 4)   /* P04: Camera PWDN */
#define XL9555_PIN_OV_RESET     (1U << 5)   /* P05: Camera RESET */
#define XL9555_PIN_GBC_LED      (1U << 6)   /* P06: ATK_MODULE LED */
#define XL9555_PIN_GBC_KEY      (1U << 7)   /* P07: ATK_MODULE KEY */
#define XL9555_PIN_RGB_BL       (1U << 8)   /* P10: RGB LCD Backlight */
#define XL9555_PIN_CT_RST       (1U << 9)   /* P11: Touch RST */
#define XL9555_PIN_SLCD_RST     (1U << 10)  /* P12: SPI LCD Reset */
#define XL9555_PIN_SLCD_PWR     (1U << 11)  /* P13: SPI LCD Backlight/Power (active HIGH) */
#define XL9555_PIN_KEY3         (1U << 12)  /* P14: KEY3 (Input, active LOW) */
#define XL9555_PIN_KEY2         (1U << 13)  /* P15: KEY2 (Input, active LOW) */
#define XL9555_PIN_KEY1         (1U << 14)  /* P16: KEY1 (Input, active LOW) */
#define XL9555_PIN_KEY0         (1U << 15)  /* P17: KEY0 (Input, active LOW) */

/* Direction mask: 1 = Input (P00, P01, P14..P17), 0 = Output */
#define XL9555_DIR_CONFIG       0xF003U

/* Shared SPI2 Bus (1.3" ST7789 SPI LCD + MicroSD TF Card) */
#define BOARD_SPI_HOST          SPI2_HOST
#define BOARD_SPI_SCK_GPIO      GPIO_NUM_12
#define BOARD_SPI_MOSI_GPIO     GPIO_NUM_11
#define BOARD_SPI_MISO_GPIO     GPIO_NUM_13

/* 1.3" IPS ST7789 SPI LCD (240x240) */
#define BOARD_LCD_CS_GPIO       GPIO_NUM_21
#define BOARD_LCD_DC_GPIO       GPIO_NUM_40
#define BOARD_LCD_WIDTH         240
#define BOARD_LCD_HEIGHT        240
#define BOARD_LCD_SPI_HZ        (40 * 1000 * 1000)

/* MicroSD / TF Card (SPI mode on SPI2) */
#define BOARD_SD_CS_GPIO        GPIO_NUM_2
#define BOARD_SD_MOUNT_POINT    "/sdcard"

/* ES8388 Full-Duplex I2S0 Pins */
#define BOARD_I2S_MCLK_GPIO     GPIO_NUM_3
#define BOARD_I2S_BCK_GPIO      GPIO_NUM_46
#define BOARD_I2S_WS_GPIO       GPIO_NUM_9
#define BOARD_I2S_DOUT_GPIO     GPIO_NUM_10  /* ESP32-S3 TX -> ES8388 DSDIN */
#define BOARD_I2S_DIN_GPIO      GPIO_NUM_14  /* ES8388 ASDOUT -> ESP32-S3 RX */

/* Potentiometer RV1 on ADC1 Channel 7 (GPIO8) */
#define BOARD_POT_ADC_UNIT      ADC_UNIT_1
#define BOARD_POT_ADC_CHANNEL   ADC_CHANNEL_7
