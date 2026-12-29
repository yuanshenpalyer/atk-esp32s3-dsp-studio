#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "board_pins.h"
#include "bsp_es8388.h"
#include "bsp_i2c.h"
#include "bsp_lcd.h"
#include "bsp_sdcard.h"
#include "bsp_sensors.h"
#include "bsp_xl9555.h"
#include "dsp_engine.h"
#include "ui_gfx.h"
#include "wav_storage.h"
#include "web_studio.h"

static const char *TAG = "atk_dsp_main";

/* Shared cross-core application state protected by lightweight spinlock/mutex */
static SemaphoreHandle_t s_state_lock = NULL;
static dsp_engine_t      s_dsp;
static dsp_params_t      s_shared_params;
static dsp_telemetry_t   s_shared_telem;
static ui_sys_status_t   s_sys_status;
static volatile ui_view_t s_cur_view = UI_VIEW_SCOPE_FFT;
static volatile bool     s_route_dirty = true;
static float             s_base_cutoff_hz = 2600.0f;

static void apply_audio_hardware_route(const dsp_params_t *p)
{
    switch (p->source_mode) {
    case DSP_SRC_MIC_ANALYZER:
        /* MIC active for FFT/Scope, speaker amp disabled to prevent acoustic feedback */
        bsp_audio_set_route(true, false, false);
        break;
    case DSP_SRC_MIC_LIVE_FX:
        /* Full-duplex live FX: recommend headphones; speaker enabled at conservative volume */
        bsp_audio_set_route(true, true, !p->mute);
        bsp_audio_set_volume(26, 16);
        break;
    case DSP_SRC_SYNTH:
    case DSP_SRC_SD_PLAYBACK:
    default:
        /* Synth / Playback: DAC + speaker amp active at rich volume */
        bsp_audio_set_route(false, true, !p->mute);
        bsp_audio_set_volume(26, 24);
        break;
    }
}

/* Parse incoming JSON control command from PC Web Console or Python Studio */
static void on_web_control(const char *json_str, void *user_ctx)
{
    (void)user_ctx;
    cJSON *root = cJSON_Parse(json_str);
    if (!root) return;

    cJSON *cmd = cJSON_GetObjectItem(root, "cmd");
    if (!cJSON_IsString(cmd)) {
        cJSON_Delete(root);
        return;
    }

    if (strcmp(cmd->valuestring, "view") == 0) {
        cJSON *idx = cJSON_GetObjectItem(root, "index");
        if (cJSON_IsNumber(idx) && idx->valueint >= 0 && idx->valueint < UI_VIEW_COUNT) {
            s_cur_view = (ui_view_t)idx->valueint;
        }
    } else if (strcmp(cmd->valuestring, "rec") == 0) {
        if (wav_recorder_is_active()) {
            wav_recorder_stop();
        } else {
            wav_recorder_start(NULL, 0);
        }
    } else if (strcmp(cmd->valuestring, "set") == 0) {
        xSemaphoreTake(s_state_lock, portMAX_DELAY);
        cJSON *it;
        if ((it = cJSON_GetObjectItem(root, "source")) && cJSON_IsNumber(it)) {
            int v = it->valueint;
            if (v >= 0 && v < DSP_SRC_COUNT && v != (int)s_shared_params.source_mode) {
                s_shared_params.source_mode = (dsp_source_mode_t)v;
                s_route_dirty = true;
            }
        }
        if ((it = cJSON_GetObjectItem(root, "fx")) && cJSON_IsNumber(it)) {
            int v = it->valueint;
            if (v >= 0 && v < DSP_FX_COUNT && v != (int)s_shared_params.fx_preset) {
                dsp_apply_fx_preset(&s_shared_params, (dsp_fx_preset_t)v);
                s_base_cutoff_hz = s_shared_params.cutoff_hz;
            }
        }
        if ((it = cJSON_GetObjectItem(root, "filter")) && cJSON_IsNumber(it)) {
            int v = it->valueint;
            if (v >= 0 && v < DSP_FILTER_COUNT) s_shared_params.filter_type = (dsp_filter_type_t)v;
        }
        if ((it = cJSON_GetObjectItem(root, "wave")) && cJSON_IsNumber(it)) {
            int v = it->valueint;
            if (v >= 0 && v < SYNTH_WAVE_COUNT) s_shared_params.synth_wave = (synth_wave_t)v;
        }
        if ((it = cJSON_GetObjectItem(root, "cutoff")) && cJSON_IsNumber(it)) {
            s_base_cutoff_hz = (float)it->valuedouble;
            s_shared_params.cutoff_hz = s_base_cutoff_hz;
        }
        if ((it = cJSON_GetObjectItem(root, "q")) && cJSON_IsNumber(it)) {
            s_shared_params.filter_q = (float)it->valuedouble;
        }
        if ((it = cJSON_GetObjectItem(root, "delay_ms")) && cJSON_IsNumber(it)) {
            s_shared_params.delay_ms = (float)it->valuedouble;
        }
        if ((it = cJSON_GetObjectItem(root, "fb")) && cJSON_IsNumber(it)) {
            s_shared_params.delay_feedback = (float)it->valuedouble;
        }
        if ((it = cJSON_GetObjectItem(root, "mix")) && cJSON_IsNumber(it)) {
            s_shared_params.delay_mix = (float)it->valuedouble;
        }
        if ((it = cJSON_GetObjectItem(root, "bpm")) && cJSON_IsNumber(it)) {
            s_shared_params.synth_bpm = (float)it->valuedouble;
        }
        if ((it = cJSON_GetObjectItem(root, "mute")) && cJSON_IsNumber(it)) {
            bool m = (it->valueint != 0);
            if (m != s_shared_params.mute) {
                s_shared_params.mute = m;
                s_route_dirty = true;
            }
        }
        if ((it = cJSON_GetObjectItem(root, "tilt")) && cJSON_IsNumber(it)) {
            s_shared_params.tilt_mod_enable = (it->valueint != 0);
        }
        if ((it = cJSON_GetObjectItem(root, "arp")) && cJSON_IsNumber(it)) {
            s_shared_params.synth_arp_enable = (it->valueint != 0);
        }
        xSemaphoreGive(s_state_lock);
    }

    cJSON_Delete(root);
}

/* =========================================================================
 * CORE 1: Real-Time Hard-Deadline Audio DSP Task (Priority 20)
 * Budget: 256 samples @ 32 kHz = 8,000 us per block. Zero heap allocations!
 * ========================================================================= */
static void audio_dsp_task(void *arg)
{
    (void)arg;
    static int16_t rx_buf[AUDIO_FRAME_SAMPLES * 2];
    static int16_t tx_buf[AUDIO_FRAME_SAMPLES * 2];
    static dsp_telemetry_t local_telem;
    memset(&local_telem, 0, sizeof(local_telem));
    snprintf(local_telem.note_name, sizeof(local_telem.note_name), "---");

    ESP_LOGI(TAG, "Core 1 Audio DSP task started");

    while (1) {
        size_t bytes_rd = 0;
        /* Pull live MIC block via I2S0 DMA (also serves as master 32kHz clock pacemaker) */
        bsp_audio_read(rx_buf, AUDIO_FRAME_SAMPLES, &bytes_rd, 50);

        /* Snapshot active parameters without holding lock during math */
        if (xSemaphoreTake(s_state_lock, 0) == pdTRUE) {
            s_dsp.params = s_shared_params;
            xSemaphoreGive(s_state_lock);
        }

        int64_t t0 = esp_timer_get_time();
        dsp_engine_process_block(&s_dsp, rx_buf, tx_buf, AUDIO_FRAME_SAMPLES, &local_telem);
        local_telem.dsp_cpu_us = (uint32_t)(esp_timer_get_time() - t0);

        /* Push to I2S0 DAC DMA */
        size_t bytes_wr = 0;
        bsp_audio_write(tx_buf, AUDIO_FRAME_SAMPLES, &bytes_wr, 50);

        /* Non-blocking push to PSRAM WAV recorder ring buffer */
        if (wav_recorder_is_active()) {
            const int16_t *rec_src = (s_dsp.params.source_mode == DSP_SRC_MIC_ANALYZER) ? rx_buf : tx_buf;
            wav_recorder_push_pcm(rec_src, AUDIO_FRAME_SAMPLES);
        }

        /* Publish telemetry snapshot for UI & WebSocket tasks */
        if (xSemaphoreTake(s_state_lock, 0) == pdTRUE) {
            s_shared_telem = local_telem;
            xSemaphoreGive(s_state_lock);
        }
    }
}

/* =========================================================================
 * CORE 0: Sensor Fusion + Key Input + Hardware Routing Task (50 Hz)
 * ========================================================================= */
static void sensor_input_task(void *arg)
{
    (void)arg;
    bsp_sensors_data_t sens;
    memset(&sens, 0, sizeof(sens));
    bool prev_hand_near = false;
    uint32_t led_cnt = 0;
    uint32_t sd_check_cnt = 0;

    while (1) {
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000ULL);
        bsp_sensors_update(&sens, now_ms);
        bsp_key_event_t key = bsp_keys_poll(now_ms);

        xSemaphoreTake(s_state_lock, portMAX_DELAY);

        /* 1. Handle 4 physical keys (KEY0..KEY3 on XL9555) */
        switch (key) {
        case BSP_KEY0_SHORT:
            s_cur_view = (ui_view_t)((s_cur_view + 1) % UI_VIEW_COUNT);
            break;
        case BSP_KEY1_SHORT:
            if (s_cur_view == UI_VIEW_SYNTH_SEQ) {
                s_shared_params.synth_wave = (synth_wave_t)((s_shared_params.synth_wave + 1) % SYNTH_WAVE_COUNT);
            } else {
                s_shared_params.source_mode = (dsp_source_mode_t)((s_shared_params.source_mode + 1) % 3);
                s_route_dirty = true;
            }
            break;
        case BSP_KEY1_LONG:
            s_shared_params.tilt_mod_enable = !s_shared_params.tilt_mod_enable;
            break;
        case BSP_KEY2_SHORT: {
            dsp_fx_preset_t next_fx = (dsp_fx_preset_t)((s_shared_params.fx_preset + 1) % DSP_FX_COUNT);
            dsp_apply_fx_preset(&s_shared_params, next_fx);
            s_base_cutoff_hz = s_shared_params.cutoff_hz;
            break;
        }
        case BSP_KEY2_LONG:
            s_shared_params.mute = !s_shared_params.mute;
            s_route_dirty = true;
            break;
        case BSP_KEY3_SHORT:
            if (s_cur_view == UI_VIEW_SYNTH_SEQ) {
                s_shared_params.synth_arp_enable = !s_shared_params.synth_arp_enable;
            } else {
                if (wav_recorder_is_active()) {
                    wav_recorder_stop();
                } else {
                    wav_recorder_start(NULL, 0);
                }
            }
            break;
        default:
            break;
        }

        /* 2. AP3216C non-contact hand-wave toggle mute (anti-howling safety gesture!) */
        if (sens.hand_near && !prev_hand_near) {
            s_shared_params.mute = !s_shared_params.mute;
            s_route_dirty = true;
        }
        prev_hand_near = sens.hand_near;

        /* 3. QMA6100P tilt angle + RV1 potentiometer real-time DSP modulation */
        if (s_shared_params.tilt_mod_enable && sens.qma_ready) {
            /* Roll (-45..+45 deg) sweeps filter cutoff exponentially (250 Hz .. 7500 Hz) */
            float roll_norm = (sens.roll_deg + 45.0f) / 90.0f;
            if (roll_norm < 0.0f) roll_norm = 0.0f;
            if (roll_norm > 1.0f) roll_norm = 1.0f;
            s_shared_params.cutoff_hz = 250.0f * powf(30.0f, roll_norm);

            /* Pitch (-45..+45 deg) bends synth pitch */
            float bend = sens.pitch_deg / 45.0f;
            if (bend < -1.0f) bend = -1.0f;
            if (bend > 1.0f)  bend = 1.0f;
            s_shared_params.synth_detune = bend;
        } else {
            s_shared_params.cutoff_hz = s_base_cutoff_hz;
            s_shared_params.synth_detune = 0.0f;
        }

        /* RV1 Potentiometer smoothly controls output gain (0.15 .. 1.45) when P3 jumper is fitted */
        if (sens.adc_ready) {
            s_shared_params.output_gain = 0.20f + sens.pot_norm * 1.25f;
        }

        /* Update system telemetry struct */
        s_sys_status.pitch_deg    = sens.pitch_deg;
        s_sys_status.roll_deg     = sens.roll_deg;
        s_sys_status.proximity    = sens.ps_proximity;
        s_sys_status.hand_near    = sens.hand_near;
        s_sys_status.pot_norm     = sens.pot_norm;
        s_sys_status.wifi_ready   = web_studio_is_ready();
        s_sys_status.ws_clients   = web_studio_client_count();
        s_sys_status.sd_mounted   = bsp_sdcard_is_mounted();
        s_sys_status.is_recording = wav_recorder_is_active();
        s_sys_status.rec_seconds  = wav_recorder_get_seconds();
        wav_recorder_get_filename(s_sys_status.rec_filename, sizeof(s_sys_status.rec_filename));

        dsp_params_t route_snap = s_shared_params;
        bool need_route = s_route_dirty;
        s_route_dirty = false;
        xSemaphoreGive(s_state_lock);

        if (need_route) {
            apply_audio_hardware_route(&route_snap);
            bsp_beep_pulse_ms(18);
        }

        if (++sd_check_cnt >= 100) {
            sd_check_cnt = 0;
            uint32_t tot = 0, fre = 0;
            if (bsp_sdcard_get_space_mb(&tot, &fre)) {
                xSemaphoreTake(s_state_lock, portMAX_DELAY);
                s_sys_status.sd_total_mb = tot;
                s_sys_status.sd_free_mb  = fre;
                xSemaphoreGive(s_state_lock);
            }
        }

        if (++led_cnt >= (wav_recorder_is_active() ? 5 : 20)) {
            led_cnt = 0;
            bsp_led_toggle();
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* =========================================================================
 * CORE 0: Double-Buffered LCD Rendering & WebSocket Broadcast Task (~25 FPS)
 * ========================================================================= */
static void ui_network_task(void *arg)
{
    ui_gfx_t *ui = (ui_gfx_t *)arg;
    dsp_params_t    p_snap;
    dsp_telemetry_t t_snap;
    ui_sys_status_t s_snap;

    uint32_t fps_frames = 0;
    int64_t  fps_t0 = esp_timer_get_time();

    while (1) {
        xSemaphoreTake(s_state_lock, portMAX_DELAY);
        p_snap = s_shared_params;
        t_snap = s_shared_telem;
        s_snap = s_sys_status;
        xSemaphoreGive(s_state_lock);

        ui_gfx_push_waterfall(ui, t_snap.fft_bins_u8);
        ui_gfx_render(ui, s_cur_view, &s_dsp, &p_snap, &t_snap, &s_snap);
        bsp_lcd_flush_framebuffer(ui->fb);

        /* Broadcast binary telemetry frame to connected PC browsers & Python studio */
        web_studio_broadcast_telemetry(&p_snap, &t_snap, &s_snap);

        fps_frames++;
        int64_t now = esp_timer_get_time();
        if (now - fps_t0 >= 1000000LL) {
            xSemaphoreTake(s_state_lock, portMAX_DELAY);
            s_sys_status.ui_fps = fps_frames;
            xSemaphoreGive(s_state_lock);
            fps_frames = 0;
            fps_t0 = now;
        }

        vTaskDelay(pdMS_TO_TICKS(16));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== ALIENTEK DNESP32S3 Audio DSP Workstation Booting ===");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    s_state_lock = xSemaphoreCreateMutex();
    memset(&s_sys_status, 0, sizeof(s_sys_status));
    snprintf(s_sys_status.wifi_ssid, sizeof(s_sys_status.wifi_ssid), "%s", WEB_AP_SSID);
    snprintf(s_sys_status.wifi_ip,   sizeof(s_sys_status.wifi_ip),   "%s", WEB_AP_IP);

    /* 1. Initialize Board Peripherals */
    bsp_led_init();
    ESP_ERROR_CHECK(bsp_i2c_init());
    ESP_ERROR_CHECK(bsp_xl9555_init());
    ESP_ERROR_CHECK(bsp_lcd_init());
    bsp_sensors_init();
    bsp_sdcard_mount(); /* Graceful fallback if no TF card */
    ESP_ERROR_CHECK(bsp_audio_init(AUDIO_SAMPLE_RATE_HZ));

    /* 2. Allocate heavy buffers in 8MB Octal PSRAM (preserve precious internal SRAM!) */
    float *psram_delay = (float *)heap_caps_calloc(DSP_DELAY_MAX_SAMPLES, sizeof(float), MALLOC_CAP_SPIRAM);
    uint16_t *psram_fb = (uint16_t *)heap_caps_calloc(BOARD_LCD_WIDTH * BOARD_LCD_HEIGHT, sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    uint8_t  *psram_wf = (uint8_t *)heap_caps_calloc(156 * 128, sizeof(uint8_t), MALLOC_CAP_SPIRAM);

    if (!dsp_engine_init(&s_dsp, (float)AUDIO_SAMPLE_RATE_HZ, psram_delay, DSP_DELAY_MAX_SAMPLES)) {
        ESP_LOGE(TAG, "DSP engine init failed!");
        abort();
    }
    s_shared_params = s_dsp.params;
    s_base_cutoff_hz = s_shared_params.cutoff_hz;

    static ui_gfx_t s_ui;
    if (!ui_gfx_init(&s_ui, psram_fb, psram_wf)) {
        ESP_LOGE(TAG, "UI gfx init failed!");
        abort();
    }

    /* 3. Start WAV Storage & Wi-Fi PC Telemetry Studio */
    wav_storage_init(AUDIO_SAMPLE_RATE_HZ);
    web_studio_init(on_web_control, NULL);

    /* 4. Launch Dual-Core Real-Time Task Architecture */
    xTaskCreatePinnedToCore(audio_dsp_task,    "audio_dsp", 8192, NULL,  20, NULL, 1);
    xTaskCreatePinnedToCore(sensor_input_task, "sensors",   4096, NULL,   8, NULL, 0);
    xTaskCreatePinnedToCore(ui_network_task,   "ui_net",    6144, &s_ui,  6, NULL, 0);

    ESP_LOGI(TAG, "System Ready! Connect PC Wi-Fi to '%s' (pass: %s) -> http://%s",
             WEB_AP_SSID, WEB_AP_PASS, WEB_AP_IP);
}
