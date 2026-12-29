#include "dsp_engine.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TWO_PI_F 6.28318530717958647692f

/* 16-step synth arpeggiator pattern in MIDI notes (D minor pentatonic / cyberpunk lead) */
static const uint8_t k_arp_notes[16] = {
    50, 57, 62, 65, 69, 65, 62, 57,
    53, 60, 65, 69, 72, 69, 65, 60
};

static inline float clampf_val(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* Fast smooth tanh approximation for zero-aliasing soft limiter */
static inline float fast_soft_clip(float x)
{
    if (x > 2.5f) return 0.99f;
    if (x < -2.5f) return -0.99f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline float midi_to_hz(float midi_note)
{
    return 440.0f * powf(2.0f, (midi_note - 69.0f) / 12.0f);
}

void dsp_params_default(dsp_params_t *p)
{
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->source_mode     = DSP_SRC_SYNTH;       /* Playable out-of-the-box without howling! */
    p->filter_type     = DSP_FILTER_LPF;
    p->fx_preset       = DSP_FX_ECHO_DELAY;
    p->synth_wave      = SYNTH_WAVE_SAW;
    p->cutoff_hz       = 2600.0f;
    p->filter_q        = 1.4f;
    p->delay_ms        = 240.0f;
    p->delay_feedback  = 0.42f;
    p->delay_mix       = 0.35f;
    p->ringmod_hz      = 180.0f;
    p->crush_bits      = 16.0f;
    p->noise_gate_db   = -58.0f;
    p->output_gain     = 0.85f;
    p->synth_bpm       = 124.0f;
    p->synth_detune    = 0.0f;
    p->synth_arp_enable = true;
    p->tilt_mod_enable  = true;
    p->mute             = false;
}

void dsp_apply_fx_preset(dsp_params_t *p, dsp_fx_preset_t preset)
{
    if (!p) return;
    p->fx_preset = preset;
    switch (preset) {
    case DSP_FX_CLEAN:
        p->filter_type    = DSP_FILTER_BYPASS;
        p->delay_mix      = 0.0f;
        p->delay_feedback = 0.0f;
        p->crush_bits     = 16.0f;
        break;
    case DSP_FX_ECHO_DELAY:
        p->filter_type    = DSP_FILTER_LPF;
        p->cutoff_hz      = 3200.0f;
        p->filter_q       = 1.2f;
        p->delay_ms       = 260.0f;
        p->delay_feedback = 0.48f;
        p->delay_mix      = 0.38f;
        p->crush_bits     = 16.0f;
        break;
    case DSP_FX_ROBOT_RINGMOD:
        p->filter_type    = DSP_FILTER_BPF;
        p->cutoff_hz      = 1200.0f;
        p->filter_q       = 1.6f;
        p->ringmod_hz     = 165.0f;
        p->delay_mix      = 0.15f;
        p->delay_feedback = 0.25f;
        p->crush_bits     = 16.0f;
        break;
    case DSP_FX_BITCRUSHER:
        p->filter_type    = DSP_FILTER_LPF;
        p->cutoff_hz      = 4200.0f;
        p->filter_q       = 2.2f;
        p->crush_bits     = 4.5f;
        p->delay_mix      = 0.20f;
        p->delay_feedback = 0.30f;
        break;
    case DSP_FX_TELEPHONE_BPF:
        p->filter_type    = DSP_FILTER_BPF;
        p->cutoff_hz      = 1100.0f;
        p->filter_q       = 2.4f;
        p->delay_mix      = 0.0f;
        p->crush_bits     = 10.0f;
        break;
    case DSP_FX_SPACE_VERB:
        p->filter_type    = DSP_FILTER_LPF;
        p->cutoff_hz      = 2200.0f;
        p->filter_q       = 1.8f;
        p->delay_ms       = 420.0f;
        p->delay_feedback = 0.68f;
        p->delay_mix      = 0.55f;
        p->crush_bits     = 16.0f;
        break;
    default:
        break;
    }
}

void dsp_biquad_config(dsp_biquad_t *bq, dsp_filter_type_t type,
                       float sample_rate, float cutoff_hz, float q)
{
    if (!bq) return;
    if (type == DSP_FILTER_BYPASS) {
        bq->b0 = 1.0f; bq->b1 = 0.0f; bq->b2 = 0.0f;
        bq->a1 = 0.0f; bq->a2 = 0.0f;
        return;
    }

    float fc = clampf_val(cutoff_hz, 30.0f, sample_rate * 0.45f);
    float qv = clampf_val(q, 0.35f, 12.0f);
    float w0 = TWO_PI_F * fc / sample_rate;
    float cosw0 = cosf(w0);
    float sinw0 = sinf(w0);
    float alpha = sinw0 / (2.0f * qv);

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;

    switch (type) {
    case DSP_FILTER_LPF:
        b0 = (1.0f - cosw0) * 0.5f;
        b1 =  1.0f - cosw0;
        b2 = (1.0f - cosw0) * 0.5f;
        a0 =  1.0f + alpha;
        a1 = -2.0f * cosw0;
        a2 =  1.0f - alpha;
        break;
    case DSP_FILTER_HPF:
        b0 =  (1.0f + cosw0) * 0.5f;
        b1 = -(1.0f + cosw0);
        b2 =  (1.0f + cosw0) * 0.5f;
        a0 =   1.0f + alpha;
        a1 =  -2.0f * cosw0;
        a2 =   1.0f - alpha;
        break;
    case DSP_FILTER_BPF:
        b0 =  alpha;
        b1 =  0.0f;
        b2 = -alpha;
        a0 =  1.0f + alpha;
        a1 = -2.0f * cosw0;
        a2 =  1.0f - alpha;
        break;
    case DSP_FILTER_NOTCH:
        b0 =  1.0f;
        b1 = -2.0f * cosw0;
        b2 =  1.0f;
        a0 =  1.0f + alpha;
        a1 = -2.0f * cosw0;
        a2 =  1.0f - alpha;
        break;
    default:
        break;
    }

    float inv_a0 = 1.0f / a0;
    bq->b0 = b0 * inv_a0;
    bq->b1 = b1 * inv_a0;
    bq->b2 = b2 * inv_a0;
    bq->a1 = a1 * inv_a0;
    bq->a2 = a2 * inv_a0;
}

float dsp_biquad_process(dsp_biquad_t *bq, float x)
{
    float y = bq->b0 * x + bq->z1;
    bq->z1 = bq->b1 * x - bq->a1 * y + bq->z2;
    bq->z2 = bq->b2 * x - bq->a2 * y;
    return y;
}

float dsp_biquad_mag_db(const dsp_biquad_t *bq, float sample_rate, float f_hz)
{
    float w = TWO_PI_F * f_hz / sample_rate;
    float cw = cosf(w), sw = sinf(w);
    float c2w = cosf(2.0f * w), s2w = sinf(2.0f * w);

    float num_re = bq->b0 + bq->b1 * cw + bq->b2 * c2w;
    float num_im = -bq->b1 * sw - bq->b2 * s2w;
    float den_re = 1.0f + bq->a1 * cw + bq->a2 * c2w;
    float den_im = -bq->a1 * sw - bq->a2 * s2w;

    float num2 = num_re * num_re + num_im * num_im;
    float den2 = den_re * den_re + den_im * den_im + 1e-12f;
    float mag  = sqrtf(num2 / den2) + 1e-6f;
    return 20.0f * log10f(mag);
}

bool dsp_engine_init(dsp_engine_t *eng, float sample_rate,
                     float *ext_delay_buf, size_t ext_delay_samples)
{
    if (!eng || sample_rate < 8000.0f) return false;
    memset(eng, 0, sizeof(*eng));
    eng->sample_rate = sample_rate;
    dsp_params_default(&eng->params);

    if (ext_delay_buf && ext_delay_samples >= 2048) {
        eng->delay_buf = ext_delay_buf;
        eng->delay_len = ext_delay_samples;
        eng->delay_buf_owned = false;
        memset(eng->delay_buf, 0, ext_delay_samples * sizeof(float));
    } else {
        eng->delay_len = DSP_DELAY_MAX_SAMPLES;
        eng->delay_buf = (float *)calloc(eng->delay_len, sizeof(float));
        if (!eng->delay_buf) return false;
        eng->delay_buf_owned = true;
    }

    /* Precompute Hann window and FFT twiddle factors */
    for (int i = 0; i < DSP_FFT_SIZE; i++) {
        eng->hann_win[i] = 0.5f * (1.0f - cosf(TWO_PI_F * (float)i / (float)(DSP_FFT_SIZE - 1)));
    }
    for (int i = 0; i < DSP_FFT_SIZE / 2; i++) {
        float angle = -TWO_PI_F * (float)i / (float)DSP_FFT_SIZE;
        eng->fft_cos[i] = cosf(angle);
        eng->fft_sin[i] = sinf(angle);
    }

    dsp_biquad_config(&eng->biquad, eng->params.filter_type, sample_rate,
                      eng->params.cutoff_hz, eng->params.filter_q);
    eng->last_filter_type = eng->params.filter_type;
    eng->last_cutoff_hz   = eng->params.cutoff_hz;
    eng->last_q           = eng->params.filter_q;
    eng->synth_env        = 1.0f;
    return true;
}

void dsp_engine_deinit(dsp_engine_t *eng)
{
    if (!eng) return;
    if (eng->delay_buf_owned && eng->delay_buf) {
        free(eng->delay_buf);
    }
    eng->delay_buf = NULL;
    eng->delay_buf_owned = false;
}

/* Iterative Radix-2 Cooley-Tukey In-Place FFT (N = 512) */
void dsp_fft_512(const dsp_engine_t *eng, float *re, float *im)
{
    /* 1. Bit-reversal permutation */
    int j = 0;
    for (int i = 1; i < DSP_FFT_SIZE; i++) {
        int bit = DSP_FFT_SIZE >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
    }

    /* 2. Butterfly stages */
    for (int len = 2; len <= DSP_FFT_SIZE; len <<= 1) {
        int half = len >> 1;
        int step = DSP_FFT_SIZE / len;
        for (int i = 0; i < DSP_FFT_SIZE; i += len) {
            int tw_idx = 0;
            for (int k = 0; k < half; k++) {
                float wr = eng->fft_cos[tw_idx];
                float wi = eng->fft_sin[tw_idx];
                tw_idx += step;

                int p = i + k;
                int q = p + half;
                float tr = wr * re[q] - wi * im[q];
                float ti = wr * im[q] + wi * re[q];

                re[q] = re[p] - tr;
                im[q] = im[p] - ti;
                re[p] = re[p] + tr;
                im[p] = im[p] + ti;
            }
        }
    }
}

void dsp_hz_to_note(float hz, char out_note[8])
{
    static const char *k_names[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    if (hz < 45.0f || hz > 4200.0f) {
        snprintf(out_note, 8, "---");
        return;
    }
    float midi_f = 69.0f + 12.0f * log2f(hz / 440.0f);
    int midi = (int)lroundf(midi_f);
    if (midi < 0 || midi > 127) {
        snprintf(out_note, 8, "---");
        return;
    }
    int note_idx = midi % 12;
    int octave = (midi / 12) - 1;
    snprintf(out_note, 8, "%s%d", k_names[note_idx], octave);
}

/* Generate one sample of internal multi-waveform / FM synthesizer */
static float synth_next_sample(dsp_engine_t *eng)
{
    const dsp_params_t *p = &eng->params;
    float bpm = clampf_val(p->synth_bpm, 50.0f, 220.0f);
    uint32_t samples_per_step = (uint32_t)((eng->sample_rate * 60.0f) / (bpm * 4.0f));
    if (samples_per_step < 512) samples_per_step = 512;

    if (p->synth_arp_enable) {
        eng->synth_sample_in_step++;
        if (eng->synth_sample_in_step >= samples_per_step) {
            eng->synth_sample_in_step = 0;
            eng->synth_step_idx = (uint8_t)((eng->synth_step_idx + 1) & 15);
            eng->synth_env = 1.0f; /* Percussive pluck envelope trigger */
        }
    } else {
        eng->synth_env = 0.82f;
    }

    float base_midi = p->synth_arp_enable ? (float)k_arp_notes[eng->synth_step_idx] : 57.0f;
    float freq = midi_to_hz(base_midi + p->synth_detune * 7.0f);

    float phase_inc = freq / eng->sample_rate;
    eng->synth_phase += phase_inc;
    if (eng->synth_phase >= 1.0f) eng->synth_phase -= 1.0f;

    float sample = 0.0f;
    float ph = eng->synth_phase;

    switch (p->synth_wave) {
    case SYNTH_WAVE_SINE:
        sample = sinf(TWO_PI_F * ph);
        break;
    case SYNTH_WAVE_SAW:
        sample = 2.0f * ph - 1.0f;
        break;
    case SYNTH_WAVE_SQUARE:
        sample = (ph < 0.5f) ? 0.78f : -0.78f;
        break;
    case SYNTH_WAVE_TRIANGLE:
        sample = (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
        break;
    case SYNTH_WAVE_FM_BELL: {
        /* 2-operator FM synthesis (carrier : modulator = 1 : 2.756 metallic bell ratio) */
        eng->synth_mod_phase += phase_inc * 2.756f;
        if (eng->synth_mod_phase >= 1.0f) eng->synth_mod_phase -= 1.0f;
        float mod_index = 2.6f * eng->synth_env;
        float mod = sinf(TWO_PI_F * eng->synth_mod_phase) * mod_index;
        sample = sinf(TWO_PI_F * ph + mod);
        break;
    }
    default:
        sample = sinf(TWO_PI_F * ph);
        break;
    }

    /* Exponential envelope decay for crisp arpeggiated notes */
    if (p->synth_arp_enable) {
        eng->synth_env *= 0.99945f;
    }
    return sample * eng->synth_env * 0.58f;
}

/* First-peak normalized autocorrelation pitch estimator with parabolic interpolation (65..2000 Hz) */
static float estimate_pitch_hz(const float *buf, int n, float sample_rate, float rms)
{
    if (rms < 0.012f) return 0.0f;

    int min_lag = (int)(sample_rate / 2000.0f);
    int max_lag = (int)(sample_rate / 65.0f);
    if (min_lag < 8) min_lag = 8;
    if (max_lag > n / 2 - 2) max_lag = n / 2 - 2;

    float mean = 0.0f;
    for (int i = 0; i < n; i++) mean += buf[i];
    mean /= (float)n;

    float e1 = 1e-9f;
    for (int i = 0; i < n / 2; i++) {
        float d = buf[i] - mean;
        e1 += d * d;
    }

    float corr[DSP_FFT_SIZE / 2];
    float global_max = 0.0f;
    for (int lag = min_lag; lag <= max_lag; lag++) {
        float sum = 0.0f;
        float e2 = 1e-9f;
        for (int i = 0; i < n / 2; i++) {
            float a = buf[i] - mean;
            float b = buf[i + lag] - mean;
            sum += a * b;
            e2 += b * b;
        }
        float c = sum / sqrtf(e1 * e2);
        corr[lag] = c;
        if (c > global_max) global_max = c;
    }

    if (global_max < 0.58f) return 0.0f;

    /* Pick the FIRST significant peak (>= 0.85 * global_max) after a negative/low dip to avoid sub-harmonic octave errors */
    float thresh = global_max * 0.85f;
    bool dipped = false;
    int best_lag = 0;
    for (int lag = min_lag + 1; lag < max_lag; lag++) {
        if (corr[lag] < 0.25f) {
            dipped = true;
        }
        if (dipped && corr[lag] >= thresh &&
            corr[lag] >= corr[lag - 1] && corr[lag] >= corr[lag + 1]) {
            best_lag = lag;
            break;
        }
    }

    if (best_lag == 0) {
        /* Fallback: if high frequency had no dip after min_lag, scan directly for first peak */
        for (int lag = min_lag + 1; lag < max_lag; lag++) {
            if (corr[lag] >= thresh && corr[lag] >= corr[lag - 1] && corr[lag] >= corr[lag + 1]) {
                best_lag = lag;
                break;
            }
        }
    }
    if (best_lag <= min_lag || best_lag >= max_lag) return 0.0f;

    /* 3-point parabolic interpolation for sub-sample frequency precision */
    float y0 = corr[best_lag - 1];
    float y1 = corr[best_lag];
    float y2 = corr[best_lag + 1];
    float denom = (y0 - 2.0f * y1 + y2);
    float delta = (fabsf(denom) > 1e-7f) ? (0.5f * (y0 - y2) / denom) : 0.0f;
    delta = clampf_val(delta, -0.5f, 0.5f);

    return sample_rate / ((float)best_lag + delta);
}

void dsp_engine_process_block(dsp_engine_t *eng,
                              const int16_t *in_stereo,
                              int16_t *out_stereo,
                              size_t frames,
                              dsp_telemetry_t *telem)
{
    if (!eng || frames == 0) return;

    const dsp_params_t *p = &eng->params;

    /* Recompute biquad coefficients only if parameters changed meaningfully */
    if (p->filter_type != eng->last_filter_type ||
        fabsf(p->cutoff_hz - eng->last_cutoff_hz) > 2.0f ||
        fabsf(p->filter_q - eng->last_q) > 0.02f) {
        dsp_biquad_config(&eng->biquad, p->filter_type, eng->sample_rate,
                          p->cutoff_hz, p->filter_q);
        eng->last_filter_type = p->filter_type;
        eng->last_cutoff_hz   = p->cutoff_hz;
        eng->last_q           = p->filter_q;
    }

    /* Pre-calculate per-block DSP constants */
    float gate_thresh = powf(10.0f, p->noise_gate_db / 20.0f);
    size_t delay_samples = (size_t)(clampf_val(p->delay_ms, 10.0f, 950.0f) * eng->sample_rate * 0.001f);
    if (delay_samples >= eng->delay_len) delay_samples = eng->delay_len - 1;
    float fb  = clampf_val(p->delay_feedback, 0.0f, 0.85f);
    float mix = clampf_val(p->delay_mix, 0.0f, 0.90f);
    float ring_inc = TWO_PI_F * clampf_val(p->ringmod_hz, 20.0f, 2000.0f) / eng->sample_rate;
    bool use_ring  = (p->fx_preset == DSP_FX_ROBOT_RINGMOD);
    bool use_crush = (p->crush_bits < 15.5f);
    float quant_levels = use_crush ? powf(2.0f, clampf_val(p->crush_bits, 2.0f, 15.0f)) : 32768.0f;
    int crush_decim = (p->fx_preset == DSP_FX_BITCRUSHER) ? 4 : 1;

    float sum_sq = 0.0f;
    float max_abs = 0.0f;
    float min_val = 1.0f;
    float max_val = -1.0f;
    bool clipped = false;

    for (size_t i = 0; i < frames; i++) {
        float x = 0.0f;
        if (p->source_mode == DSP_SRC_SYNTH) {
            x = synth_next_sample(eng);
        } else if (in_stereo != NULL) {
            /* Mix stereo input to mono float [-1, 1] */
            float l = (float)in_stereo[i * 2] * (1.0f / 32768.0f);
            float r = (float)in_stereo[i * 2 + 1] * (1.0f / 32768.0f);
            x = 0.5f * (l + r);
        }

        float y = x;

        /* Only apply FX chain when NOT in raw analyzer mode */
        if (p->source_mode != DSP_SRC_MIC_ANALYZER) {
            /* 1. Noise Gate (for live MIC mode) */
            if (p->source_mode == DSP_SRC_MIC_LIVE_FX) {
                float abs_x = fabsf(y);
                float target_g = (abs_x > gate_thresh) ? 1.0f : 0.0f;
                float coeff = (target_g > eng->gate_env) ? 0.08f : 0.002f;
                eng->gate_env += coeff * (target_g - eng->gate_env);
                y *= eng->gate_env;
            }

            /* 2. Parametric Biquad IIR Filter */
            if (p->filter_type != DSP_FILTER_BYPASS) {
                y = dsp_biquad_process(&eng->biquad, y);
            }

            /* 3. Ring Modulator (Robot Voice / Metallic Synth) */
            if (use_ring) {
                eng->ring_phase += ring_inc;
                if (eng->ring_phase >= TWO_PI_F) eng->ring_phase -= TWO_PI_F;
                y = 0.35f * y + 0.65f * (y * sinf(eng->ring_phase));
            }

            /* 4. Bitcrusher + Sample Rate Decimator */
            if (use_crush) {
                if (++eng->crush_counter >= crush_decim) {
                    eng->crush_counter = 0;
                    eng->crush_held = floorf(y * quant_levels + 0.5f) / quant_levels;
                }
                y = eng->crush_held;
            }

            /* 5. PSRAM Circular Feedback Delay / Echo Line */
            if (mix > 0.005f && eng->delay_buf != NULL) {
                size_t read_idx = (eng->delay_write_idx + eng->delay_len - delay_samples) % eng->delay_len;
                float delayed = eng->delay_buf[read_idx];
                eng->delay_buf[eng->delay_write_idx] = fast_soft_clip(y + delayed * fb);
                eng->delay_write_idx++;
                if (eng->delay_write_idx >= eng->delay_len) eng->delay_write_idx = 0;
                y = y * (1.0f - mix) + delayed * mix;
            }

            /* 6. Output Gain + Soft Limiter */
            y *= p->output_gain;
            if (fabsf(y) > 0.96f) clipped = true;
            y = fast_soft_clip(y);
        }

        /* Feed analysis ring buffer (post-FX in FX/Synth modes, raw MIC in Analyzer mode) */
        float ana_s = (p->source_mode == DSP_SRC_MIC_ANALYZER) ? x : y;
        eng->ana_ring[eng->ana_write_pos] = ana_s;
        eng->ana_write_pos = (eng->ana_write_pos + 1) & (DSP_FFT_SIZE * 2 - 1);

        sum_sq += ana_s * ana_s;
        float a = fabsf(ana_s);
        if (a > max_abs) max_abs = a;
        if (ana_s < min_val) min_val = ana_s;
        if (ana_s > max_val) max_val = ana_s;

        /* Write stereo output PCM */
        if (out_stereo != NULL) {
            float out_f = (p->mute || p->source_mode == DSP_SRC_MIC_ANALYZER) ? 0.0f : y;
            int32_t s16 = (int32_t)(out_f * 32767.0f);
            if (s16 > 32767) s16 = 32767;
            if (s16 < -32768) s16 = -32768;
            out_stereo[i * 2]     = (int16_t)s16;
            out_stereo[i * 2 + 1] = (int16_t)s16;
        }
    }

    eng->frame_counter++;
    if (!telem) return;

    /* Copy latest 512 contiguous samples for FFT & Triggered Oscilloscope */
    float recent[DSP_FFT_SIZE];
    size_t mask = (DSP_FFT_SIZE * 2) - 1;
    size_t start_idx = (eng->ana_write_pos + DSP_FFT_SIZE) & mask;
    for (int i = 0; i < DSP_FFT_SIZE; i++) {
        recent[i] = eng->ana_ring[(start_idx + (size_t)i) & mask];
    }

    /* 1. Triggered Oscilloscope Extraction (rising-edge zero-crossing with hysteresis) */
    int trig_pos = 0;
    bool armed = false;
    bool locked = false;
    int search_end = DSP_FFT_SIZE - DSP_SCOPE_SAMPLES - 1;
    for (int i = 1; i < search_end; i++) {
        if (!armed && recent[i] < -0.015f) {
            armed = true;
        } else if (armed && recent[i - 1] <= 0.0f && recent[i] > 0.005f) {
            trig_pos = i;
            locked = true;
            break;
        }
    }
    for (int i = 0; i < DSP_SCOPE_SAMPLES; i++) {
        float s = clampf_val(recent[trig_pos + i], -1.0f, 1.0f);
        telem->scope_wave[i] = (int16_t)(s * 32767.0f);
    }
    telem->trigger_locked = locked;

    /* 2. Apply Hann Window & Run 512-point Radix-2 FFT */
    for (int i = 0; i < DSP_FFT_SIZE; i++) {
        eng->fft_re[i] = recent[i] * eng->hann_win[i];
        eng->fft_im[i] = 0.0f;
    }
    dsp_fft_512(eng, eng->fft_re, eng->fft_im);

    /* 3. Convert FFT magnitude to dBFS (128 compressed bins for waterfall/Web + 32 log bars) */
    const float inv_n = 2.0f / (float)DSP_FFT_SIZE;
    float mag_db[DSP_FFT_BINS];
    for (int k = 0; k < DSP_FFT_BINS; k++) {
        float m = sqrtf(eng->fft_re[k] * eng->fft_re[k] + eng->fft_im[k] * eng->fft_im[k]) * inv_n;
        float db = 20.0f * log10f(m + 1e-6f);
        mag_db[k] = clampf_val(db, -84.0f, 0.0f);
    }

    /* 128 bins (average pairs of 256 bins) scaled to 0..255 (-80dB..0dB) */
    for (int i = 0; i < 128; i++) {
        float db = 0.5f * (mag_db[i * 2] + mag_db[i * 2 + 1]);
        float norm = clampf_val((db + 80.0f) / 80.0f, 0.0f, 1.0f);
        telem->fft_bins_u8[i] = (uint8_t)(norm * 255.0f);
    }

    /* 32 logarithmic frequency bands (62 Hz .. 15 kHz) with smooth decay + gravity peak-hold */
    const float f_min = 62.5f;
    const float f_max = eng->sample_rate * 0.47f;
    const float bin_hz = eng->sample_rate / (float)DSP_FFT_SIZE;
    for (int b = 0; b < DSP_SPECTRUM_BARS; b++) {
        float f0 = f_min * powf(f_max / f_min, (float)b / (float)DSP_SPECTRUM_BARS);
        float f1 = f_min * powf(f_max / f_min, (float)(b + 1) / (float)DSP_SPECTRUM_BARS);
        int k0 = (int)(f0 / bin_hz);
        int k1 = (int)(f1 / bin_hz);
        if (k0 < 1) k0 = 1;
        if (k1 <= k0) k1 = k0 + 1;
        if (k1 >= DSP_FFT_BINS) k1 = DSP_FFT_BINS - 1;

        float peak_db = -84.0f;
        for (int k = k0; k <= k1; k++) {
            if (mag_db[k] > peak_db) peak_db = mag_db[k];
        }
        float level = clampf_val((peak_db + 74.0f) / 72.0f, 0.0f, 1.0f) * 100.0f;

        /* Fast attack, smooth exponential release */
        if (level > eng->bar_smooth[b]) {
            eng->bar_smooth[b] = 0.35f * eng->bar_smooth[b] + 0.65f * level;
        } else {
            eng->bar_smooth[b] = 0.82f * eng->bar_smooth[b] + 0.18f * level;
        }

        /* Peak-hold with gravitational acceleration */
        if (eng->bar_smooth[b] >= eng->bar_peak_f[b]) {
            eng->bar_peak_f[b] = eng->bar_smooth[b];
            eng->bar_peak_vel[b] = 0.0f;
        } else {
            eng->bar_peak_vel[b] += 0.14f;
            eng->bar_peak_f[b] -= eng->bar_peak_vel[b];
            if (eng->bar_peak_f[b] < eng->bar_smooth[b]) {
                eng->bar_peak_f[b] = eng->bar_smooth[b];
            }
        }

        telem->bar_levels[b] = (uint8_t)clampf_val(eng->bar_smooth[b], 0.0f, 100.0f);
        telem->bar_peaks[b]  = (uint8_t)clampf_val(eng->bar_peak_f[b],  0.0f, 100.0f);
    }

    /* 4. Metering & Pitch Detection */
    float rms = sqrtf(sum_sq / (float)frames + 1e-12f);
    telem->rms_dbfs  = clampf_val(20.0f * log10f(rms + 1e-6f), -96.0f, 0.0f);
    telem->peak_dbfs = clampf_val(20.0f * log10f(max_abs + 1e-6f), -96.0f, 0.0f);
    telem->vpp_norm  = max_val - min_val;
    telem->clipping  = clipped;
    telem->synth_step = eng->synth_step_idx;
    telem->frame_counter = eng->frame_counter;

    /* Run pitch estimation every 4 frames (~32 ms) to save CPU while keeping UI crisp */
    if ((eng->frame_counter & 3U) == 0) {
        float pitch = estimate_pitch_hz(recent, DSP_FFT_SIZE, eng->sample_rate, rms);
        telem->dominant_hz = pitch;
        dsp_hz_to_note(pitch, telem->note_name);
    }
}
