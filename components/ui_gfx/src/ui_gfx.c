#include "ui_gfx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FB_W 240
#define FB_H 240
#define WF_ROWS 156

static inline uint16_t rgb565_be(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t c = (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
    return (uint16_t)((c >> 8) | (c << 8));
}

/* Color palette (dark instrument theme) */
#define C_BG        rgb565_be(8, 12, 18)
#define C_PANEL     rgb565_be(16, 24, 36)
#define C_GRID      rgb565_be(26, 40, 56)
#define C_BORDER    rgb565_be(48, 72, 98)
#define C_TEXT      rgb565_be(228, 238, 248)
#define C_MUTED     rgb565_be(128, 150, 174)
#define C_CYAN      rgb565_be(0, 224, 255)
#define C_GREEN     rgb565_be(0, 255, 136)
#define C_AMBER     rgb565_be(255, 196, 0)
#define C_RED       rgb565_be(255, 64, 88)
#define C_MAGENTA   rgb565_be(220, 80, 255)
#define C_WHITE     rgb565_be(255, 255, 255)

/* Compact 5x7 ASCII font (chars 32..126, 5 column bytes per glyph, LSB = top row) */
static const uint8_t k_font5x7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /*   */ {0x00,0x00,0x5F,0x00,0x00}, /* ! */
    {0x00,0x07,0x00,0x07,0x00}, /* " */ {0x14,0x7F,0x14,0x7F,0x14}, /* # */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* $ */ {0x23,0x13,0x08,0x64,0x62}, /* % */
    {0x36,0x49,0x55,0x22,0x50}, /* & */ {0x00,0x05,0x03,0x00,0x00}, /* ' */
    {0x00,0x1C,0x22,0x41,0x00}, /* ( */ {0x00,0x41,0x22,0x1C,0x00}, /* ) */
    {0x14,0x08,0x3E,0x08,0x14}, /* * */ {0x08,0x08,0x3E,0x08,0x08}, /* + */
    {0x00,0x50,0x30,0x00,0x00}, /* , */ {0x08,0x08,0x08,0x08,0x08}, /* - */
    {0x00,0x60,0x60,0x00,0x00}, /* . */ {0x20,0x10,0x08,0x04,0x02}, /* / */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0 */ {0x00,0x42,0x7F,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */ {0x21,0x41,0x45,0x4B,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4 */ {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6 */ {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */ {0x06,0x49,0x49,0x29,0x1E}, /* 9 */
    {0x00,0x36,0x36,0x00,0x00}, /* : */ {0x00,0x56,0x36,0x00,0x00}, /* ; */
    {0x08,0x14,0x22,0x41,0x00}, /* < */ {0x14,0x14,0x14,0x14,0x14}, /* = */
    {0x00,0x41,0x22,0x14,0x08}, /* > */ {0x02,0x01,0x51,0x09,0x06}, /* ? */
    {0x32,0x49,0x79,0x41,0x3E}, /* @ */ {0x7E,0x11,0x11,0x11,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */ {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */ {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */ {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */ {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */ {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */ {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */ {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */ {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */ {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */ {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */ {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */ {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */ {0x00,0x7F,0x41,0x41,0x00}, /* [ */
    {0x02,0x04,0x08,0x10,0x20}, /* \ */ {0x00,0x41,0x41,0x7F,0x00}, /* ] */
    {0x04,0x02,0x01,0x02,0x04}, /* ^ */ {0x40,0x40,0x40,0x40,0x40}, /* _ */
    {0x00,0x01,0x02,0x04,0x00}, /* ` */ {0x20,0x54,0x54,0x54,0x78}, /* a */
    {0x7F,0x48,0x44,0x44,0x38}, /* b */ {0x38,0x44,0x44,0x44,0x20}, /* c */
    {0x38,0x44,0x44,0x48,0x7F}, /* d */ {0x38,0x54,0x54,0x54,0x18}, /* e */
    {0x08,0x7E,0x09,0x01,0x02}, /* f */ {0x0C,0x52,0x52,0x52,0x3E}, /* g */
    {0x7F,0x08,0x04,0x04,0x78}, /* h */ {0x00,0x44,0x7D,0x40,0x00}, /* i */
    {0x20,0x40,0x44,0x3D,0x00}, /* j */ {0x7F,0x10,0x28,0x44,0x00}, /* k */
    {0x00,0x41,0x7F,0x40,0x00}, /* l */ {0x7C,0x04,0x18,0x04,0x78}, /* m */
    {0x7C,0x08,0x04,0x04,0x78}, /* n */ {0x38,0x44,0x44,0x44,0x38}, /* o */
    {0x7C,0x14,0x14,0x14,0x08}, /* p */ {0x08,0x14,0x14,0x18,0x7C}, /* q */
    {0x7C,0x08,0x04,0x04,0x08}, /* r */ {0x48,0x54,0x54,0x54,0x20}, /* s */
    {0x04,0x3F,0x44,0x40,0x20}, /* t */ {0x3C,0x40,0x40,0x20,0x7C}, /* u */
    {0x1C,0x20,0x40,0x20,0x1C}, /* v */ {0x3C,0x40,0x30,0x40,0x3C}, /* w */
    {0x44,0x28,0x10,0x28,0x44}, /* x */ {0x0C,0x50,0x50,0x50,0x3C}, /* y */
    {0x44,0x64,0x54,0x4C,0x44}, /* z */ {0x00,0x08,0x36,0x41,0x00}, /* { */
    {0x00,0x00,0x7F,0x00,0x00}, /* | */ {0x00,0x41,0x36,0x08,0x00}, /* } */
    {0x10,0x08,0x08,0x10,0x08}, /* ~ */
};

static inline void put_px(uint16_t *fb, int x, int y, uint16_t c)
{
    if ((unsigned)x < FB_W && (unsigned)y < FB_H) {
        fb[y * FB_W + x] = c;
    }
}

static void fill_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0) return;

    for (int row = y; row < y + h; row++) {
        uint16_t *dst = &fb[row * FB_W + x];
        for (int col = 0; col < w; col++) {
            dst[col] = c;
        }
    }
}

static void draw_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    fill_rect(fb, x, y, w, 1, c);
    fill_rect(fb, x, y + h - 1, w, 1, c);
    fill_rect(fb, x, y, 1, h, c);
    fill_rect(fb, x + w - 1, y, 1, h, c);
}

static void draw_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (1) {
        put_px(fb, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void draw_char(uint16_t *fb, int x, int y, char ch, uint16_t c, int scale)
{
    if (ch < 32 || ch > 126) ch = '?';
    const uint8_t *glyph = k_font5x7[ch - 32];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1U << row)) {
                if (scale == 1) {
                    put_px(fb, x + col, y + row, c);
                } else {
                    fill_rect(fb, x + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
    }
}

static void draw_text(uint16_t *fb, int x, int y, const char *s, uint16_t c, int scale)
{
    int cur_x = x;
    while (*s) {
        draw_char(fb, cur_x, y, *s++, c, scale);
        cur_x += 6 * scale;
    }
}

static void build_waterfall_lut(uint16_t lut[256])
{
    /* Smooth 5-stop Plasma/Thermal colormap: black -> indigo -> cyan -> yellow -> white */
    for (int i = 0; i < 256; i++) {
        float t = (float)i / 255.0f;
        uint8_t r, g, b;
        if (t < 0.25f) {
            float u = t / 0.25f;
            r = (uint8_t)(u * 20.0f);
            g = (uint8_t)(u * 35.0f);
            b = (uint8_t)(16.0f + u * 130.0f);
        } else if (t < 0.50f) {
            float u = (t - 0.25f) / 0.25f;
            r = (uint8_t)(20.0f - u * 15.0f);
            g = (uint8_t)(35.0f + u * 185.0f);
            b = (uint8_t)(146.0f + u * 95.0f);
        } else if (t < 0.78f) {
            float u = (t - 0.50f) / 0.28f;
            r = (uint8_t)(5.0f + u * 250.0f);
            g = (uint8_t)(220.0f - u * 20.0f);
            b = (uint8_t)(241.0f - u * 235.0f);
        } else {
            float u = (t - 0.78f) / 0.22f;
            r = 255;
            g = (uint8_t)(200.0f + u * 55.0f);
            b = (uint8_t)(6.0f + u * 249.0f);
        }
        lut[i] = rgb565_be(r, g, b);
    }
}

bool ui_gfx_init(ui_gfx_t *ui, uint16_t *ext_fb, uint8_t *ext_wf_ring)
{
    if (!ui) return false;
    memset(ui, 0, sizeof(*ui));
    ui->fb = ext_fb ? ext_fb : (uint16_t *)calloc(FB_W * FB_H, sizeof(uint16_t));
    ui->wf_ring = ext_wf_ring ? ext_wf_ring : (uint8_t *)calloc(WF_ROWS * 128, sizeof(uint8_t));
    if (!ui->fb || !ui->wf_ring) return false;
    build_waterfall_lut(ui->wf_lut);
    return true;
}

void ui_gfx_push_waterfall(ui_gfx_t *ui, const uint8_t fft_bins_u8[128])
{
    if (!ui || !ui->wf_ring) return;
    memcpy(&ui->wf_ring[ui->wf_head * 128], fft_bins_u8, 128);
    ui->wf_head = (ui->wf_head + 1) % WF_ROWS;
}

static const char *src_name(dsp_source_mode_t m)
{
    switch (m) {
    case DSP_SRC_MIC_ANALYZER: return "MIC-ANA";
    case DSP_SRC_MIC_LIVE_FX:  return "MIC-FX";
    case DSP_SRC_SYNTH:        return "SYNTH";
    case DSP_SRC_SD_PLAYBACK:  return "SD-PLAY";
    default:                   return "UNK";
    }
}

static const char *fx_name(dsp_fx_preset_t f)
{
    switch (f) {
    case DSP_FX_CLEAN:         return "CLEAN";
    case DSP_FX_ECHO_DELAY:    return "ECHO";
    case DSP_FX_ROBOT_RINGMOD: return "ROBOT";
    case DSP_FX_BITCRUSHER:    return "CRUSH";
    case DSP_FX_TELEPHONE_BPF: return "PHONE";
    case DSP_FX_SPACE_VERB:    return "SPACE";
    default:                   return "---";
    }
}

static const char *filt_name(dsp_filter_type_t f)
{
    switch (f) {
    case DSP_FILTER_BYPASS: return "BYP";
    case DSP_FILTER_LPF:    return "LPF";
    case DSP_FILTER_HPF:    return "HPF";
    case DSP_FILTER_BPF:    return "BPF";
    case DSP_FILTER_NOTCH:  return "NOTCH";
    default:                return "---";
    }
}

static const char *wave_name(synth_wave_t w)
{
    switch (w) {
    case SYNTH_WAVE_SINE:     return "SINE";
    case SYNTH_WAVE_SAW:      return "SAW";
    case SYNTH_WAVE_SQUARE:   return "SQUARE";
    case SYNTH_WAVE_TRIANGLE: return "TRI";
    case SYNTH_WAVE_FM_BELL:  return "FM-BELL";
    default:                  return "---";
    }
}

static void draw_header_bar(uint16_t *fb, const char *title,
                            const dsp_params_t *p, const ui_sys_status_t *sys)
{
    fill_rect(fb, 0, 0, FB_W, 22, C_PANEL);
    fill_rect(fb, 0, 22, FB_W, 1, C_BORDER);

    draw_text(fb, 6, 7, title, C_CYAN, 1);

    /* Source badge */
    fill_rect(fb, 76, 4, 48, 14, rgb565_be(24, 48, 72));
    draw_text(fb, 80, 7, src_name(p->source_mode), C_TEXT, 1);

    /* FX badge */
    fill_rect(fb, 128, 4, 38, 14, rgb565_be(48, 28, 66));
    draw_text(fb, 132, 7, fx_name(p->fx_preset), C_MAGENTA, 1);

    /* Recording / Mute / Wi-Fi indicator */
    if (sys->is_recording) {
        fill_rect(fb, 172, 4, 32, 14, C_RED);
        draw_text(fb, 176, 7, "REC", C_WHITE, 1);
    } else if (p->mute) {
        fill_rect(fb, 172, 4, 32, 14, C_AMBER);
        draw_text(fb, 175, 7, "MUTE", C_BG, 1);
    } else if (sys->wifi_ready) {
        draw_text(fb, 174, 7, sys->ws_clients > 0 ? "WS*" : "AP", sys->ws_clients > 0 ? C_GREEN : C_MUTED, 1);
    }

    char fps_s[12];
    snprintf(fps_s, sizeof(fps_s), "%luF", (unsigned long)sys->ui_fps);
    draw_text(fb, 210, 7, fps_s, C_MUTED, 1);
}

static void draw_footer_bar(uint16_t *fb, const char *hint)
{
    fill_rect(fb, 0, 224, FB_W, 16, C_PANEL);
    fill_rect(fb, 0, 223, FB_W, 1, C_BORDER);
    draw_text(fb, 6, 228, hint, C_MUTED, 1);
}

static void render_scope_fft(uint16_t *fb, const dsp_params_t *p,
                             const dsp_telemetry_t *t, const ui_sys_status_t *sys)
{
    draw_header_bar(fb, "DSP SCOPE", p, sys);

    /* Top Box: Oscilloscope (y = 26 .. 118, h = 92) */
    const int sx = 4, sy = 26, sw = 232, sh = 92;
    fill_rect(fb, sx, sy, sw, sh, rgb565_be(6, 14, 12));
    draw_rect(fb, sx, sy, sw, sh, C_BORDER);

    /* Grid lines */
    int mid_y = sy + sh / 2;
    for (int gx = sx + 29; gx < sx + sw; gx += 29) {
        for (int gy = sy + 2; gy < sy + sh - 2; gy += 4) put_px(fb, gx, gy, C_GRID);
    }
    for (int gx = sx + 2; gx < sx + sw - 2; gx += 3) put_px(fb, gx, mid_y, C_GRID);

    /* Draw waveform trace */
    int prev_y = mid_y;
    for (int i = 0; i < sw - 2 && i < DSP_SCOPE_SAMPLES; i++) {
        int val = t->scope_wave[i];
        int py = mid_y - (val * (sh / 2 - 4)) / 32768;
        if (py < sy + 2) py = sy + 2;
        if (py > sy + sh - 3) py = sy + sh - 3;
        if (i > 0) {
            draw_line(fb, sx + i, prev_y, sx + i + 1, py, t->clipping ? C_RED : C_GREEN);
        }
        prev_y = py;
    }

    /* Overlay trigger & pitch readout */
    draw_text(fb, sx + 5, sy + 4, t->trigger_locked ? "TRIG" : "FREE",
              t->trigger_locked ? C_CYAN : C_AMBER, 1);
    char info[36];
    if (t->dominant_hz > 40.0f) {
        snprintf(info, sizeof(info), "%5.1fHz %s", t->dominant_hz, t->note_name);
    } else {
        snprintf(info, sizeof(info), "RMS %5.1fdB", t->rms_dbfs);
    }
    draw_text(fb, sx + 96, sy + 4, info, C_TEXT, 1);

    /* Bottom Box: 32-Band Log FFT Spectrum (y = 122 .. 212, h = 90) */
    const int fx = 4, fy = 122, fw = 232, fh = 90;
    fill_rect(fb, fx, fy, fw, fh, rgb565_be(10, 14, 22));
    draw_rect(fb, fx, fy, fw, fh, C_BORDER);

    const int bar_w = 5;
    const int bar_gap = 2;
    const int start_x = fx + 5;
    const int base_y = fy + fh - 4;
    const int max_h = fh - 16;

    for (int b = 0; b < DSP_SPECTRUM_BARS; b++) {
        int bx = start_x + b * (bar_w + bar_gap);
        int bh = (t->bar_levels[b] * max_h) / 100;
        int pk = (t->bar_peaks[b] * max_h) / 100;

        uint16_t col = C_CYAN;
        if (t->bar_levels[b] > 80) col = C_RED;
        else if (t->bar_levels[b] > 55) col = C_AMBER;
        else if (t->bar_levels[b] > 30) col = C_GREEN;

        if (bh > 0) {
            fill_rect(fb, bx, base_y - bh, bar_w, bh, col);
        }
        if (pk > 1) {
            fill_rect(fb, bx, base_y - pk - 1, bar_w, 2, C_WHITE);
        }
    }

    char sub[40];
    snprintf(sub, sizeof(sub), "%s Fc:%4.0fHz Q:%.1f", filt_name(p->filter_type), p->cutoff_hz, p->filter_q);
    draw_text(fb, fx + 5, fy + 4, sub, C_AMBER, 1);

    /* Horizontal VU meter strip (y = 215 .. 220) */
    float vu_norm = (t->rms_dbfs + 70.0f) / 70.0f;
    if (vu_norm < 0.0f) vu_norm = 0.0f;
    if (vu_norm > 1.0f) vu_norm = 1.0f;
    int vu_w = (int)(vu_norm * 232.0f);
    fill_rect(fb, 4, 215, 232, 6, C_PANEL);
    fill_rect(fb, 4, 215, vu_w, 6, vu_norm > 0.85f ? C_RED : (vu_norm > 0.6f ? C_AMBER : C_GREEN));

    draw_footer_bar(fb, "K0:VIEW K1:SRC K2:FX K3:REC");
}

static void render_waterfall(ui_gfx_t *ui, const dsp_params_t *p,
                             const dsp_telemetry_t *t, const ui_sys_status_t *sys)
{
    uint16_t *fb = ui->fb;
    draw_header_bar(fb, "WATERFALL", p, sys);

    /* Draw 156 scrolling rows (newest at top y=26, oldest at bottom y=181) */
    const int y0 = 26;
    for (int r = 0; r < WF_ROWS; r++) {
        int ring_row = (ui->wf_head - 1 - r + WF_ROWS) % WF_ROWS;
        const uint8_t *bins = &ui->wf_ring[ring_row * 128];
        uint16_t *dst = &fb[(y0 + r) * FB_W];
        for (int x = 0; x < FB_W; x++) {
            int bin = (x * 127) / (FB_W - 1);
            dst[x] = ui->wf_lut[bins[bin]];
        }
    }

    /* Frequency scale ticks */
    fill_rect(fb, 0, 183, FB_W, 38, C_PANEL);
    draw_text(fb, 4,   186, "0k", C_MUTED, 1);
    draw_text(fb, 56,  186, "4k", C_MUTED, 1);
    draw_text(fb, 114, 186, "8k", C_MUTED, 1);
    draw_text(fb, 168, 186, "12k", C_MUTED, 1);
    draw_text(fb, 214, 186, "16k", C_MUTED, 1);

    char line[44];
    snprintf(line, sizeof(line), "PITCH:%6.1fHz (%s)  RMS:%4.0fdB",
             t->dominant_hz, t->note_name, t->rms_dbfs);
    draw_text(fb, 6, 202, line, C_CYAN, 1);

    draw_footer_bar(fb, "K0:VIEW K1:SRC K2:FX K3:REC");
}

static void render_dsp_sensors(uint16_t *fb, const dsp_engine_t *eng,
                               const dsp_params_t *p, const dsp_telemetry_t *t,
                               const ui_sys_status_t *sys)
{
    draw_header_bar(fb, "DSP+SENS", p, sys);

    /* Bode Magnitude Plot Box (y = 26 .. 114, h = 88) */
    const int bx = 6, by = 26, bw = 228, bh = 88;
    fill_rect(fb, bx, by, bw, bh, rgb565_be(10, 16, 26));
    draw_rect(fb, bx, by, bw, bh, C_BORDER);

    int zero_y = by + 26; /* 0 dB line */
    for (int gx = bx + 2; gx < bx + bw - 2; gx += 4) put_px(fb, gx, zero_y, C_GRID);

    int prev_y = zero_y;
    for (int i = 0; i < bw - 4; i++) {
        float norm = (float)i / (float)(bw - 4);
        float freq = 50.0f * powf(14000.0f / 50.0f, norm);
        float db = dsp_biquad_mag_db(&eng->biquad, eng->sample_rate, freq);
        if (db > 14.0f) db = 14.0f;
        if (db < -36.0f) db = -36.0f;
        int py = zero_y - (int)(db * 1.55f);
        if (py < by + 2) py = by + 2;
        if (py > by + bh - 3) py = by + bh - 3;
        if (i > 0) draw_line(fb, bx + 2 + i - 1, prev_y, bx + 2 + i, py, C_AMBER);
        prev_y = py;
    }

    char ftxt[40];
    snprintf(ftxt, sizeof(ftxt), "BODE %s Fc:%.0fHz Q:%.1f",
             filt_name(p->filter_type), p->cutoff_hz, p->filter_q);
    draw_text(fb, bx + 5, by + 4, ftxt, C_TEXT, 1);

    /* Sensor Telemetry Panel */
    char buf[44];
    snprintf(buf, sizeof(buf), "IMU P:%+5.1f  R:%+5.1f  %s",
             sys->pitch_deg, sys->roll_deg, p->tilt_mod_enable ? "[MOD ON]" : "[OFF]");
    draw_text(fb, 8, 122, buf, C_CYAN, 1);

    snprintf(buf, sizeof(buf), "AP3216 PS:%4u  %s",
             (unsigned)sys->proximity, sys->hand_near ? "HAND-MUTE!" : "CLEAR");
    draw_text(fb, 8, 138, buf, sys->hand_near ? C_RED : C_GREEN, 1);

    /* RV1 Potentiometer Bar */
    snprintf(buf, sizeof(buf), "RV1 POT: %3d%%  DELAY:%3.0fms",
             (int)(sys->pot_norm * 100.0f), p->delay_ms);
    draw_text(fb, 8, 154, buf, C_TEXT, 1);
    fill_rect(fb, 8, 166, 224, 8, C_PANEL);
    fill_rect(fb, 8, 166, (int)(sys->pot_norm * 224.0f), 8, C_MAGENTA);

    /* Core 1 Real-Time DSP Load Bar (budget = 8000 us per 256-sample frame) */
    float load_pct = (float)t->dsp_cpu_us / 80.0f;
    if (load_pct > 100.0f) load_pct = 100.0f;
    snprintf(buf, sizeof(buf), "CORE1 DSP: %4luus / 8000us (%.0f%%)",
             (unsigned long)t->dsp_cpu_us, load_pct);
    draw_text(fb, 8, 182, buf, C_AMBER, 1);
    fill_rect(fb, 8, 194, 224, 8, C_PANEL);
    fill_rect(fb, 8, 194, (int)(load_pct * 2.24f), 8, load_pct > 75.0f ? C_RED : C_GREEN);

    draw_text(fb, 8, 208, "LONG K1:TILT-MOD  LONG K2:MUTE", C_MUTED, 1);
    draw_footer_bar(fb, "K0:VIEW K1:SRC K2:FX K3:REC");
}

static void render_synth_seq(uint16_t *fb, const dsp_params_t *p,
                             const dsp_telemetry_t *t, const ui_sys_status_t *sys)
{
    draw_header_bar(fb, "SYNTH ARP", p, sys);

    char hdr[40];
    snprintf(hdr, sizeof(hdr), "WAVE: %-7s  BPM: %.0f", wave_name(p->synth_wave), p->synth_bpm);
    draw_text(fb, 10, 32, hdr, C_CYAN, 1);

    /* Large current note display */
    draw_text(fb, 12, 48, t->note_name, C_GREEN, 3);
    char hz_s[24];
    snprintf(hz_s, sizeof(hz_s), "%6.1f Hz", t->dominant_hz);
    draw_text(fb, 118, 56, hz_s, C_TEXT, 1);
    snprintf(hz_s, sizeof(hz_s), "Fc: %4.0f Hz", p->cutoff_hz);
    draw_text(fb, 118, 70, hz_s, C_AMBER, 1);

    /* 16-Step Arpeggiator Pad Grid (2 rows x 8 cols) */
    draw_text(fb, 10, 88, "16-STEP SEQUENCER:", C_MUTED, 1);
    for (int i = 0; i < 16; i++) {
        int col = i % 8;
        int row = i / 8;
        int px = 10 + col * 28;
        int py = 102 + row * 28;
        bool active = (i == t->synth_step) && (p->source_mode == DSP_SRC_SYNTH);
        uint16_t fill = active ? C_GREEN : rgb565_be(22, 34, 48);
        fill_rect(fb, px, py, 24, 22, fill);
        draw_rect(fb, px, py, 24, 22, active ? C_WHITE : C_BORDER);
        char num[4];
        snprintf(num, sizeof(num), "%02d", i + 1);
        draw_text(fb, px + 6, py + 7, num, active ? C_BG : C_MUTED, 1);
    }

    /* Mini live waveform strip */
    const int wy = 166, wh = 48;
    fill_rect(fb, 8, wy, 224, wh, rgb565_be(6, 14, 12));
    draw_rect(fb, 8, wy, 224, wh, C_BORDER);
    int mid = wy + wh / 2;
    int py0 = mid;
    for (int i = 0; i < 222; i++) {
        int py = mid - (t->scope_wave[i] * (wh / 2 - 3)) / 32768;
        if (i > 0) draw_line(fb, 9 + i - 1, py0, 9 + i, py, C_MAGENTA);
        py0 = py;
    }

    draw_footer_bar(fb, "K0:VIEW K1:WAVE K2:FX K3:ARP");
}

static void render_sync_storage(uint16_t *fb, const dsp_params_t *p,
                                const dsp_telemetry_t *t, const ui_sys_status_t *sys)
{
    (void)t;
    draw_header_bar(fb, "PC SYNC", p, sys);

    fill_rect(fb, 8, 30, 224, 78, C_PANEL);
    draw_rect(fb, 8, 30, 224, 78, C_BORDER);
    draw_text(fb, 14, 36, "WI-FI PC OSCILLOSCOPE", C_CYAN, 1);

    char line[64];
    snprintf(line, sizeof(line), "SSID: %.24s", sys->wifi_ssid);
    draw_text(fb, 14, 52, line, C_TEXT, 1);
    draw_text(fb, 14, 66, "PASS: 12345678", C_MUTED, 1);
    snprintf(line, sizeof(line), "URL : http://%.18s", sys->wifi_ip);
    draw_text(fb, 14, 80, line, C_GREEN, 1);
    snprintf(line, sizeof(line), "WS CLIENTS: %d", sys->ws_clients);
    draw_text(fb, 14, 94, line, sys->ws_clients > 0 ? C_GREEN : C_AMBER, 1);

    fill_rect(fb, 8, 116, 224, 82, C_PANEL);
    draw_rect(fb, 8, 116, 224, 82, C_BORDER);
    draw_text(fb, 14, 122, "TF CARD WAV STORAGE", C_AMBER, 1);

    if (sys->sd_mounted) {
        snprintf(line, sizeof(line), "SD: OK (%lu/%lu MB FREE)",
                 (unsigned long)sys->sd_free_mb, (unsigned long)sys->sd_total_mb);
        draw_text(fb, 14, 138, line, C_GREEN, 1);
        if (sys->is_recording) {
            snprintf(line, sizeof(line), "REC: %.14s (%02lu:%02lu)",
                     sys->rec_filename,
                     (unsigned long)((sys->rec_seconds / 60) % 100),
                     (unsigned long)(sys->rec_seconds % 60));
            draw_text(fb, 14, 156, line, C_RED, 1);
        } else {
            draw_text(fb, 14, 156, "STATE: READY (KEY3 TO REC)", C_TEXT, 1);
        }
        draw_text(fb, 14, 174, "PC SYNC: /api/files + Python", C_MUTED, 1);
    } else {
        draw_text(fb, 14, 142, "SD: NOT INSERTED", C_RED, 1);
        draw_text(fb, 14, 160, "Insert FAT32 TF Card for", C_MUTED, 1);
        draw_text(fb, 14, 174, "WAV Recording & PC Sync.", C_MUTED, 1);
    }

    draw_text(fb, 10, 206, "ALIENTEK DNESP32S3 N16R8", C_MUTED, 1);
    draw_footer_bar(fb, "K0:VIEW K1:SRC K2:FX K3:REC");
}

void ui_gfx_render(ui_gfx_t *ui,
                   ui_view_t view,
                   const dsp_engine_t *eng,
                   const dsp_params_t *params,
                   const dsp_telemetry_t *telem,
                   const ui_sys_status_t *sys)
{
    if (!ui || !ui->fb) return;

    /* Clear background */
    fill_rect(ui->fb, 0, 0, FB_W, FB_H, C_BG);

    switch (view) {
    case UI_VIEW_SCOPE_FFT:
        render_scope_fft(ui->fb, params, telem, sys);
        break;
    case UI_VIEW_WATERFALL:
        render_waterfall(ui, params, telem, sys);
        break;
    case UI_VIEW_DSP_SENSORS:
        render_dsp_sensors(ui->fb, eng, params, telem, sys);
        break;
    case UI_VIEW_SYNTH_SEQ:
        render_synth_seq(ui->fb, params, telem, sys);
        break;
    case UI_VIEW_SYNC_STORAGE:
        render_sync_storage(ui->fb, params, telem, sys);
        break;
    default:
        render_scope_fft(ui->fb, params, telem, sys);
        break;
    }
}
