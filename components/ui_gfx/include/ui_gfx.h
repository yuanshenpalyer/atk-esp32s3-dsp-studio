#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "dsp_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_VIEW_SCOPE_FFT = 0,   /* Dual Oscilloscope + 32-band FFT + Pitch */
    UI_VIEW_WATERFALL,       /* Real-time Scrolling Pseudocolor Spectrogram */
    UI_VIEW_DSP_SENSORS,     /* Filter Bode Plot + IMU/Proximity/Pot/CPU Telemetry */
    UI_VIEW_SYNTH_SEQ,       /* 16-Step Sequencer + Waveform + Pitch */
    UI_VIEW_SYNC_STORAGE,    /* Wi-Fi AP/IP + WebSocket + TF Card Recorder Status */
    UI_VIEW_COUNT
} ui_view_t;

typedef struct {
    bool     wifi_ready;
    char     wifi_ssid[32];
    char     wifi_ip[20];
    int      ws_clients;

    bool     sd_mounted;
    uint32_t sd_total_mb;
    uint32_t sd_free_mb;
    bool     is_recording;
    uint32_t rec_seconds;
    char     rec_filename[32];

    float    pitch_deg;
    float    roll_deg;
    uint16_t proximity;
    bool     hand_near;
    float    pot_norm;
    uint32_t ui_fps;
} ui_sys_status_t;

typedef struct {
    uint16_t *fb;            /* 240x240 big-endian RGB565 framebuffer (115.2 KB) */
    uint8_t  *wf_ring;       /* Waterfall history ring: 128 bins x 160 rows (20.5 KB) */
    int       wf_head;
    uint16_t  wf_lut[256];   /* Precomputed Plasma/Turbo RGB565-BE colormap */
} ui_gfx_t;

bool ui_gfx_init(ui_gfx_t *ui, uint16_t *ext_fb, uint8_t *ext_wf_ring);
void ui_gfx_push_waterfall(ui_gfx_t *ui, const uint8_t fft_bins_u8[128]);
void ui_gfx_render(ui_gfx_t *ui,
                   ui_view_t view,
                   const dsp_engine_t *eng,
                   const dsp_params_t *params,
                   const dsp_telemetry_t *telem,
                   const ui_sys_status_t *sys);

#ifdef __cplusplus
}
#endif
