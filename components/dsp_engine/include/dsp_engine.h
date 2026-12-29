#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DSP_FFT_SIZE            512
#define DSP_FFT_BINS            (DSP_FFT_SIZE / 2)   /* 256 bins (0..Fs/2) */
#define DSP_SPECTRUM_BARS       32
#define DSP_SCOPE_SAMPLES       240
#define DSP_DELAY_MAX_SAMPLES   32000                /* 1.0 sec @ 32 kHz (128 KB float) */

typedef enum {
    DSP_SRC_MIC_ANALYZER = 0, /* MIC -> Analyzer only (speaker muted by default, zero howling) */
    DSP_SRC_MIC_LIVE_FX  = 1, /* MIC -> Full DSP FX Chain -> Headphone / Low-vol Speaker */
    DSP_SRC_SYNTH        = 2, /* Internal Wavetable/FM Synth + Sequencer -> DSP FX -> Speaker */
    DSP_SRC_SD_PLAYBACK  = 3, /* External PCM stream (TF card WAV) -> DSP FX -> Speaker */
    DSP_SRC_COUNT
} dsp_source_mode_t;

typedef enum {
    DSP_FILTER_BYPASS = 0,
    DSP_FILTER_LPF,
    DSP_FILTER_HPF,
    DSP_FILTER_BPF,
    DSP_FILTER_NOTCH,
    DSP_FILTER_COUNT
} dsp_filter_type_t;

typedef enum {
    DSP_FX_CLEAN = 0,
    DSP_FX_ECHO_DELAY,
    DSP_FX_ROBOT_RINGMOD,
    DSP_FX_BITCRUSHER,
    DSP_FX_TELEPHONE_BPF,
    DSP_FX_SPACE_VERB,
    DSP_FX_COUNT
} dsp_fx_preset_t;

typedef enum {
    SYNTH_WAVE_SINE = 0,
    SYNTH_WAVE_SAW,
    SYNTH_WAVE_SQUARE,
    SYNTH_WAVE_TRIANGLE,
    SYNTH_WAVE_FM_BELL,
    SYNTH_WAVE_COUNT
} synth_wave_t;

typedef struct {
    dsp_source_mode_t source_mode;
    dsp_filter_type_t filter_type;
    dsp_fx_preset_t   fx_preset;
    synth_wave_t      synth_wave;

    float cutoff_hz;          /* 80 .. 12000 Hz */
    float filter_q;           /* 0.5 .. 8.0 */
    float delay_ms;           /* 20 .. 800 ms */
    float delay_feedback;     /* 0.0 .. 0.82 */
    float delay_mix;          /* 0.0 .. 0.85 */
    float ringmod_hz;         /* 40 .. 1200 Hz */
    float crush_bits;         /* 2.0 .. 16.0 bits */
    float noise_gate_db;      /* -72 .. -20 dBFS */
    float output_gain;        /* 0.0 .. 2.0 */
    float synth_bpm;          /* 60 .. 200 BPM */
    float synth_detune;       /* -1.0 .. +1.0 (semitones/bend from IMU) */
    bool  synth_arp_enable;   /* 16-step arpeggiator ON/OFF */
    bool  tilt_mod_enable;    /* QMA6100P tilt modulates cutoff & pitch */
    bool  mute;               /* Master output mute (e.g., AP3216C hand wave) */
} dsp_params_t;

typedef struct {
    int16_t  scope_wave[DSP_SCOPE_SAMPLES];   /* Trigger-locked waveform for LCD & Web */
    uint8_t  fft_bins_u8[128];                /* Compressed 0..255 log-dB FFT (128 bins) */
    uint8_t  bar_levels[DSP_SPECTRUM_BARS];   /* 0..100 smoothed 32-band spectrum */
    uint8_t  bar_peaks[DSP_SPECTRUM_BARS];    /* 0..100 falling peak-hold markers */

    float    rms_dbfs;                        /* -96 .. 0 dBFS */
    float    peak_dbfs;                       /* -96 .. 0 dBFS */
    float    vpp_norm;                        /* 0.0 .. 2.0 peak-to-peak normalized */
    float    dominant_hz;                     /* Estimated pitch / fundamental Hz */
    char     note_name[8];                    /* e.g. "A4", "C#5", "---" */
    uint8_t  synth_step;                      /* Current 0..15 arpeggiator step */
    uint32_t dsp_cpu_us;                      /* Processing time per 256-sample frame */
    uint32_t frame_counter;
    bool     trigger_locked;
    bool     clipping;
} dsp_telemetry_t;

/* Biquad filter state (Direct Form II Transposed) */
typedef struct {
    float b0, b1, b2;
    float a1, a2;
    float z1, z2;
} dsp_biquad_t;

typedef struct {
    float sample_rate;

    /* Working parameters & smoothed coefficients */
    dsp_params_t params;
    dsp_biquad_t biquad;
    dsp_filter_type_t last_filter_type;
    float last_cutoff_hz;
    float last_q;

    /* Noise gate envelope */
    float gate_env;

    /* Ring modulator oscillator */
    float ring_phase;

    /* Bitcrusher sample-and-hold */
    int   crush_counter;
    float crush_held;

    /* Delay / Echo circular buffer (can live in PSRAM) */
    float   *delay_buf;
    size_t   delay_len;
    size_t   delay_write_idx;
    bool     delay_buf_owned;

    /* Synthesizer state */
    float    synth_phase;
    float    synth_mod_phase;
    float    synth_env;
    uint32_t synth_sample_in_step;
    uint8_t  synth_step_idx;

    /* Analysis sliding ring buffer (512 samples for FFT + Triggered Scope) */
    float    ana_ring[DSP_FFT_SIZE * 2];
    size_t   ana_write_pos;

    /* Precomputed FFT tables */
    float    hann_win[DSP_FFT_SIZE];
    float    fft_cos[DSP_FFT_SIZE / 2];
    float    fft_sin[DSP_FFT_SIZE / 2];
    float    fft_re[DSP_FFT_SIZE];
    float    fft_im[DSP_FFT_SIZE];

    /* Spectrum bar smoothing */
    float    bar_smooth[DSP_SPECTRUM_BARS];
    float    bar_peak_f[DSP_SPECTRUM_BARS];
    float    bar_peak_vel[DSP_SPECTRUM_BARS];

    uint32_t frame_counter;
} dsp_engine_t;

/**
 * @brief Initialize default DSP parameters.
 */
void dsp_params_default(dsp_params_t *p);

/**
 * @brief Apply an FX preset cleanly to parameters.
 */
void dsp_apply_fx_preset(dsp_params_t *p, dsp_fx_preset_t preset);

/**
 * @brief Initialize DSP engine.
 * @param ext_delay_buf Optional external PSRAM buffer of `ext_delay_samples` floats.
 *                      If NULL, allocates internally with malloc/calloc.
 */
bool dsp_engine_init(dsp_engine_t *eng, float sample_rate,
                     float *ext_delay_buf, size_t ext_delay_samples);

void dsp_engine_deinit(dsp_engine_t *eng);

/**
 * @brief Update biquad coefficients (RBJ Audio EQ Cookbook).
 */
void dsp_biquad_config(dsp_biquad_t *bq, dsp_filter_type_t type,
                       float sample_rate, float cutoff_hz, float q);

float dsp_biquad_process(dsp_biquad_t *bq, float x);

/**
 * @brief Evaluate biquad magnitude response |H(f)| in dB at frequency f_hz (for UI curve).
 */
float dsp_biquad_mag_db(const dsp_biquad_t *bq, float sample_rate, float f_hz);

/**
 * @brief In-place 512-point Radix-2 Cooley-Tukey FFT.
 */
void dsp_fft_512(const dsp_engine_t *eng, float *re, float *im);

/**
 * @brief Process one stereo audio block (e.g. 256 stereo frames):
 *  - Reads mic/external PCM (or generates synth audio)
 *  - Runs DSP FX chain -> writes output stereo int16 PCM
 *  - Updates FFT spectrum, triggered oscilloscope waveform, and pitch estimate into `telem`
 */
void dsp_engine_process_block(dsp_engine_t *eng,
                              const int16_t *in_stereo,
                              int16_t *out_stereo,
                              size_t frames,
                              dsp_telemetry_t *telem);

/**
 * @brief Utility: convert frequency in Hz to nearest musical note string (e.g. "A4").
 */
void dsp_hz_to_note(float hz, char out_note[8]);

#ifdef __cplusplus
}
#endif
