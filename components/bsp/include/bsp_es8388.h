#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AUDIO_SAMPLE_RATE_HZ    32000
#define AUDIO_FRAME_SAMPLES     256   /* 8.0 ms per block @ 32 kHz */

/**
 * @brief Initialize ES8388 codec over I2C0 and full-duplex I2S0 (16-bit stereo).
 */
esp_err_t bsp_audio_init(uint32_t sample_rate_hz);

/**
 * @brief Configure ES8388 full-duplex routing:
 *  - adc_en: enable onboard MIC capture
 *  - dac_en: enable DAC playback
 *  - spk_en: enable onboard speaker power amp (XL9555 SPK_EN)
 */
void bsp_audio_set_route(bool adc_en, bool dac_en, bool spk_en);

/**
 * @brief Set headphone & speaker output volume (0..33).
 */
void bsp_audio_set_volume(uint8_t hp_vol, uint8_t spk_vol);

/**
 * @brief Set microphone PGA gain (0..8 -> 0..+24dB in 3dB steps).
 */
void bsp_audio_set_mic_gain(uint8_t gain_step);

/**
 * @brief Blocking I2S DMA read/write (interleaved stereo int16: L, R, L, R...).
 */
esp_err_t bsp_audio_read(int16_t *dst_stereo, size_t stereo_frames, size_t *out_bytes, uint32_t timeout_ms);
esp_err_t bsp_audio_write(const int16_t *src_stereo, size_t stereo_frames, size_t *out_bytes, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif
