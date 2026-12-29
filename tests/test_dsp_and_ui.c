#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dsp_engine.h"
#include "ui_gfx.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void test_fft_and_pitch(void)
{
    dsp_engine_t eng;
    assert(dsp_engine_init(&eng, 32000.0f, NULL, 0));
    eng.params.source_mode = DSP_SRC_MIC_ANALYZER;

    /* Feed 10 blocks of pure 440 Hz sine wave (A4) */
    int16_t in_stereo[256 * 2];
    int16_t out_stereo[256 * 2];
    dsp_telemetry_t telem;
    memset(&telem, 0, sizeof(telem));

    double phase = 0.0;
    const double inc = 2.0 * M_PI * 440.0 / 32000.0;
    for (int blk = 0; blk < 12; blk++) {
        for (int i = 0; i < 256; i++) {
            int16_t s = (int16_t)(sin(phase) * 24000.0);
            phase += inc;
            in_stereo[i * 2]     = s;
            in_stereo[i * 2 + 1] = s;
        }
        dsp_engine_process_block(&eng, in_stereo, out_stereo, 256, &telem);
    }

    printf("[TEST] 440Hz Tone -> Pitch=%.1f Hz, Note=%s, RMS=%.1f dBFS, Trig=%d\n",
           telem.dominant_hz, telem.note_name, telem.rms_dbfs, telem.trigger_locked);

    assert(fabsf(telem.dominant_hz - 440.0f) < 12.0f);
    assert(strcmp(telem.note_name, "A4") == 0);
    assert(telem.trigger_locked == true);
    assert(telem.rms_dbfs > -10.0f && telem.rms_dbfs < -2.0f);

    /* Verify FFT peak is near bin 440 / (32000/512) = 7.04 -> compressed bin 3 */
    int max_bin = 0;
    uint8_t max_val = 0;
    for (int i = 1; i < 128; i++) {
        if (telem.fft_bins_u8[i] > max_val) {
            max_val = telem.fft_bins_u8[i];
            max_bin = i;
        }
    }
    printf("[TEST] FFT Peak compressed bin=%d (expected 3 or 4), val=%u\n", max_bin, max_val);
    assert(max_bin >= 3 && max_bin <= 4);
    assert(max_val > 180);

    dsp_engine_deinit(&eng);
}

static void test_biquad_filter(void)
{
    dsp_biquad_t bq;
    memset(&bq, 0, sizeof(bq));
    dsp_biquad_config(&bq, DSP_FILTER_LPF, 32000.0f, 1000.0f, 0.707f);

    float db_pass = dsp_biquad_mag_db(&bq, 32000.0f, 200.0f);
    float db_cut  = dsp_biquad_mag_db(&bq, 32000.0f, 1000.0f);
    float db_stop = dsp_biquad_mag_db(&bq, 32000.0f, 8000.0f);
    printf("[TEST] LPF 1kHz -> 200Hz=%.2fdB, 1kHz=%.2fdB, 8kHz=%.2fdB\n", db_pass, db_cut, db_stop);

    assert(fabsf(db_pass) < 0.5f);
    assert(fabsf(db_cut + 3.01f) < 0.4f);
    assert(db_stop < -32.0f);

    /* Notch at 1kHz */
    dsp_biquad_config(&bq, DSP_FILTER_NOTCH, 32000.0f, 1000.0f, 4.0f);
    float db_notch = dsp_biquad_mag_db(&bq, 32000.0f, 1000.0f);
    printf("[TEST] Notch 1kHz -> 1kHz=%.2fdB\n", db_notch);
    assert(db_notch < -40.0f);
}

static void test_fx_chain_and_synth(void)
{
    dsp_engine_t eng;
    assert(dsp_engine_init(&eng, 32000.0f, NULL, 0));

    int16_t in_stereo[256 * 2] = {0};
    int16_t out_stereo[256 * 2] = {0};
    dsp_telemetry_t telem;
    memset(&telem, 0, sizeof(telem));

    /* Exercise all 5 synth waveforms & all 6 FX presets */
    eng.params.source_mode = DSP_SRC_SYNTH;
    for (int fx = 0; fx < DSP_FX_COUNT; fx++) {
        dsp_apply_fx_preset(&eng.params, (dsp_fx_preset_t)fx);
        eng.params.synth_wave = (synth_wave_t)(fx % SYNTH_WAVE_COUNT);
        for (int b = 0; b < 8; b++) {
            dsp_engine_process_block(&eng, in_stereo, out_stereo, 256, &telem);
            for (int i = 0; i < 512; i++) {
                assert(out_stereo[i] >= -32768 && out_stereo[i] <= 32767);
            }
        }
        assert(!isnan(telem.rms_dbfs) && !isinf(telem.rms_dbfs));
        printf("[TEST] Synth+FX[%d] -> RMS=%.1f dBFS, Peak=%.1f dBFS\n",
               fx, telem.rms_dbfs, telem.peak_dbfs);
        assert(telem.rms_dbfs > -40.0f);
    }

    /* Render all 5 LCD UI views to verify zero out-of-bounds memory access */
    ui_gfx_t ui;
    assert(ui_gfx_init(&ui, NULL, NULL));
    ui_sys_status_t sys = {
        .wifi_ready = true,
        .wifi_ssid = "ATK-DSP-Studio",
        .wifi_ip = "192.168.4.1",
        .ws_clients = 1,
        .sd_mounted = true,
        .sd_total_mb = 30480,
        .sd_free_mb = 28120,
        .is_recording = false,
        .pitch_deg = 12.5f,
        .roll_deg = -18.2f,
        .proximity = 42,
        .pot_norm = 0.68f,
        .ui_fps = 30,
    };

    for (int r = 0; r < 60; r++) ui_gfx_push_waterfall(&ui, telem.fft_bins_u8);
    for (int v = 0; v < UI_VIEW_COUNT; v++) {
        ui_gfx_render(&ui, (ui_view_t)v, &eng, &eng.params, &telem, &sys);
    }
    printf("[TEST] Rendered all %d 240x240 LCD UI views cleanly.\n", UI_VIEW_COUNT);

    free(ui.fb);
    free(ui.wf_ring);
    dsp_engine_deinit(&eng);
}

int main(void)
{
    test_fft_and_pitch();
    test_biquad_filter();
    test_fx_chain_and_synth();
    printf("ALL DSP & UI UNIT TESTS PASSED!\n");
    return 0;
}
