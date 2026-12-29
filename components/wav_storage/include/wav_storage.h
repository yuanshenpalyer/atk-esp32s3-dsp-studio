#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize asynchronous PSRAM-buffered WAV recorder/player.
 */
esp_err_t wav_storage_init(uint32_t sample_rate_hz);

/**
 * @brief Start recording 16-bit stereo WAV to /sdcard/DSP_REC/REC_xxxx.wav.
 */
esp_err_t wav_recorder_start(char *out_filename, size_t max_len);

/**
 * @brief Stop recording and finalize RIFF/WAV header sizes.
 */
esp_err_t wav_recorder_stop(void);

/**
 * @brief Non-blocking lock-free push from Core 1 real-time audio task.
 * Safe to call at 32 kHz without stalling I2S DMA.
 */
void wav_recorder_push_pcm(const int16_t *stereo_pcm, size_t stereo_frames);

bool     wav_recorder_is_active(void);
uint32_t wav_recorder_get_seconds(void);
void     wav_recorder_get_filename(char *out, size_t max_len);

/**
 * @brief Build JSON array listing all WAV files in /sdcard/DSP_REC/ for PC sync API.
 */
size_t   wav_storage_list_json(char *buf, size_t buf_size);

#ifdef __cplusplus
}
#endif
