#include "bsp_es8388.h"
#include "bsp_i2c.h"
#include "bsp_xl9555.h"
#include "board_pins.h"

#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "bsp_es8388";

static i2s_chan_handle_t s_tx_chan = NULL;
static i2s_chan_handle_t s_rx_chan = NULL;

static esp_err_t es8388_wr(uint8_t reg, uint8_t val)
{
    return bsp_i2c_write_byte(BOARD_ES8388_ADDR, reg, val);
}

static esp_err_t es8388_chip_init(void)
{
    esp_err_t ret = ESP_OK;

    /* Soft reset ES8388 */
    ret |= es8388_wr(0x00, 0x80);
    ret |= es8388_wr(0x00, 0x00);
    vTaskDelay(pdMS_TO_TICKS(50));

    /* Power up analog & reference (500k VMID) */
    ret |= es8388_wr(0x01, 0x58);
    ret |= es8388_wr(0x01, 0x50);
    ret |= es8388_wr(0x02, 0xF3);
    ret |= es8388_wr(0x02, 0xF0);
    ret |= es8388_wr(0x03, 0x09); /* ADC power init */
    ret |= es8388_wr(0x00, 0x06); /* EnRef + VMIDSEL=500K */
    ret |= es8388_wr(0x04, 0x00); /* Output channels off initially */

    /* Slave mode, MCLK not divided, shared DAC/ADC LRCK */
    ret |= es8388_wr(0x08, 0x00);
    ret |= es8388_wr(0x2B, 0x80);

    /* ADC: +21dB PGA gain, L/R INPUT1 (onboard MIC), 16-bit Philips I2S, MCLK/Fs=256 */
    ret |= es8388_wr(0x09, 0x77);
    ret |= es8388_wr(0x0A, 0x00); /* LINSEL=LIN1, RINSEL=RIN1 */
    ret |= es8388_wr(0x0C, 0x4C); /* Left/Right ADC data, 16-bit Philips I2S */
    ret |= es8388_wr(0x0D, 0x02); /* MCLK/Fs = 256 */
    ret |= es8388_wr(0x10, 0x00); /* L ADC digital vol = 0dB */
    ret |= es8388_wr(0x11, 0x00); /* R ADC digital vol = 0dB */
    ret |= es8388_wr(0x12, 0x00); /* ALC off by default for accurate SPL/FFT measurement */

    /* DAC: 16-bit Philips I2S, MCLK/Fs=256, 0dB digital attenuation */
    ret |= es8388_wr(0x17, 0x18); /* 16-bit Philips I2S */
    ret |= es8388_wr(0x18, 0x02); /* MCLK/Fs = 256 */
    ret |= es8388_wr(0x1A, 0x00); /* L DAC digital vol = 0dB */
    ret |= es8388_wr(0x1B, 0x00); /* R DAC digital vol = 0dB */

    /* Mixers: route ONLY DAC to LOUT/ROUT (do NOT analog-bypass MIC directly to output!) */
    ret |= es8388_wr(0x27, 0x90); /* LD2LO=1, LI2LO=0 (no analog loopback howling) */
    ret |= es8388_wr(0x2A, 0x90); /* RD2RO=1, RI2RO=0 */

    vTaskDelay(pdMS_TO_TICKS(50));

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ES8388 I2C initialization failed!");
        return ret;
    }
    ESP_LOGI(TAG, "ES8388 codec initialized at I2C 0x%02X", BOARD_ES8388_ADDR);
    return ESP_OK;
}

esp_err_t bsp_audio_init(uint32_t sample_rate_hz)
{
    esp_err_t err = es8388_chip_init();
    if (err != ESP_OK) {
        return err;
    }

    /* Full-duplex I2S0 channel pair (ESP-IDF v5 std driver) */
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 6;
    chan_cfg.dma_frame_num = AUDIO_FRAME_SAMPLES;
    chan_cfg.auto_clear = true;

    err = i2s_new_channel(&chan_cfg, &s_tx_chan, &s_rx_chan);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s_new_channel failed: %s", esp_err_to_name(err));
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = sample_rate_hz,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
        },
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BOARD_I2S_MCLK_GPIO,
            .bclk = BOARD_I2S_BCK_GPIO,
            .ws   = BOARD_I2S_WS_GPIO,
            .dout = BOARD_I2S_DOUT_GPIO,
            .din  = BOARD_I2S_DIN_GPIO,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };

    err = i2s_channel_init_std_mode(s_tx_chan, &std_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s TX init failed: %s", esp_err_to_name(err));
        return err;
    }
    err = i2s_channel_init_std_mode(s_rx_chan, &std_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s RX init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = i2s_channel_enable(s_tx_chan);
    err |= i2s_channel_enable(s_rx_chan);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s channel enable failed: %s", esp_err_to_name(err));
        return err;
    }

    /* Enable both ADC and DAC, moderate headphone/speaker volume, speaker off by default until needed */
    bsp_audio_set_route(true, true, false);
    bsp_audio_set_volume(24, 22);
    bsp_audio_set_mic_gain(7);

    ESP_LOGI(TAG, "Full-duplex I2S0 started @ %lu Hz (frame=%d)",
             (unsigned long)sample_rate_hz, AUDIO_FRAME_SAMPLES);
    return ESP_OK;
}

void bsp_audio_set_route(bool adc_en, bool dac_en, bool spk_en)
{
    /* Reg 0x02: Chip Power Management (0 = power on, 1 = power down) */
    uint8_t r02 = 0;
    if (!dac_en) r02 |= (1U << 0) | (1U << 2) | (1U << 4) | (1U << 6);
    if (!adc_en) r02 |= (1U << 1) | (1U << 3) | (1U << 5) | (1U << 7);
    es8388_wr(0x02, r02);

    /* Reg 0x03: ADC Power (0x00 = MIC bias + ADC L/R on; 0xFF = off) */
    es8388_wr(0x03, adc_en ? 0x00 : 0xFF);

    /* Reg 0x04: DAC Power + LOUT1/ROUT1 (headphone) + LOUT2/ROUT2 (speaker) */
    uint8_t r04 = 0;
    if (dac_en) {
        r04 = 0x3C; /* Enable LOUT1/ROUT1 & LOUT2/ROUT2, DAC L/R active */
    } else {
        r04 = 0xC0; /* Power down DAC L/R, outputs disabled */
    }
    es8388_wr(0x04, r04);

    /* External speaker amplifier enable via XL9555 */
    bsp_spk_enable(spk_en && dac_en);
}

void bsp_audio_set_volume(uint8_t hp_vol, uint8_t spk_vol)
{
    if (hp_vol > 33) hp_vol = 33;
    if (spk_vol > 33) spk_vol = 33;
    es8388_wr(0x2E, hp_vol);
    es8388_wr(0x2F, hp_vol);
    es8388_wr(0x30, spk_vol);
    es8388_wr(0x31, spk_vol);
}

void bsp_audio_set_mic_gain(uint8_t gain_step)
{
    if (gain_step > 8) gain_step = 8;
    uint8_t reg = (uint8_t)((gain_step << 4) | gain_step);
    es8388_wr(0x09, reg);
}

esp_err_t bsp_audio_read(int16_t *dst_stereo, size_t stereo_frames, size_t *out_bytes, uint32_t timeout_ms)
{
    if (s_rx_chan == NULL || dst_stereo == NULL) return ESP_ERR_INVALID_STATE;
    size_t bytes_read = 0;
    esp_err_t err = i2s_channel_read(s_rx_chan, dst_stereo, stereo_frames * 2 * sizeof(int16_t),
                                     &bytes_read, pdMS_TO_TICKS(timeout_ms));
    if (out_bytes) *out_bytes = bytes_read;
    return err;
}

esp_err_t bsp_audio_write(const int16_t *src_stereo, size_t stereo_frames, size_t *out_bytes, uint32_t timeout_ms)
{
    if (s_tx_chan == NULL || src_stereo == NULL) return ESP_ERR_INVALID_STATE;
    size_t bytes_written = 0;
    esp_err_t err = i2s_channel_write(s_tx_chan, src_stereo, stereo_frames * 2 * sizeof(int16_t),
                                      &bytes_written, pdMS_TO_TICKS(timeout_ms));
    if (out_bytes) *out_bytes = bytes_written;
    return err;
}
