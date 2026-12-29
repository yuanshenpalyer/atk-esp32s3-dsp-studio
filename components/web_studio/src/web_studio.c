#include "web_studio.h"
#include "board_pins.h"
#include "wav_storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "web_studio";

/* Embedded web console HTML (linked via CMake EMBED_TXTFILES) */
extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");

#define MAX_WS_CLIENTS 4

typedef struct __attribute__((packed)) {
    uint32_t magic;            /* 0x53505344 = "DSPS" */
    uint32_t frame_id;
    float    rms_dbfs;
    float    peak_dbfs;
    float    dominant_hz;
    float    cutoff_hz;
    float    filter_q;
    float    delay_ms;
    float    delay_feedback;
    float    delay_mix;
    float    pitch_deg;
    float    roll_deg;
    float    pot_norm;
    uint32_t dsp_cpu_us;
    uint16_t proximity;
    uint8_t  source_mode;
    uint8_t  filter_type;
    uint8_t  fx_preset;
    uint8_t  synth_wave;
    uint8_t  synth_step;
    uint8_t  flags;
    char     note_name[8];
    int16_t  scope[DSP_SCOPE_SAMPLES];
    uint8_t  fft_bins[128];
} ws_telemetry_pkt_t;

_Static_assert(sizeof(ws_telemetry_pkt_t) == 680, "ws_telemetry_pkt_t wire size mismatch");

static httpd_handle_t s_server = NULL;
static web_ctrl_cb_t  s_ctrl_cb = NULL;
static void          *s_ctrl_ctx = NULL;
static bool           s_ready = false;
static SemaphoreHandle_t s_ws_lock = NULL;
static int            s_ws_fds[MAX_WS_CLIENTS] = {-1, -1, -1, -1};

static void ws_add_client(int fd)
{
    if (!s_ws_lock) return;
    xSemaphoreTake(s_ws_lock, portMAX_DELAY);
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
        if (s_ws_fds[i] == fd) { xSemaphoreGive(s_ws_lock); return; }
    }
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
        if (s_ws_fds[i] < 0) { s_ws_fds[i] = fd; break; }
    }
    xSemaphoreGive(s_ws_lock);
}

static void ws_remove_client(int fd)
{
    if (!s_ws_lock) return;
    xSemaphoreTake(s_ws_lock, portMAX_DELAY);
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
        if (s_ws_fds[i] == fd) s_ws_fds[i] = -1;
    }
    xSemaphoreGive(s_ws_lock);
}

int web_studio_client_count(void)
{
    if (!s_ws_lock) return 0;
    int cnt = 0;
    xSemaphoreTake(s_ws_lock, portMAX_DELAY);
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
        if (s_ws_fds[i] >= 0) cnt++;
    }
    xSemaphoreGive(s_ws_lock);
    return cnt;
}

bool web_studio_is_ready(void)
{
    return s_ready;
}

static esp_err_t index_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    size_t len = (size_t)(index_html_end - index_html_start);
    return httpd_resp_send(req, index_html_start, (ssize_t)len);
}

static esp_err_t api_files_handler(httpd_req_t *req)
{
    char *json = (char *)malloc(2048);
    if (!json) {
        httpd_resp_send_500(req);
        return ESP_ERR_NO_MEM;
    }
    size_t n = wav_storage_list_json(json, 2048);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    esp_err_t ret = httpd_resp_send(req, json, (ssize_t)n);
    free(json);
    return ret;
}

static esp_err_t api_download_handler(httpd_req_t *req)
{
    char query[96] = {0};
    char fname[48] = {0};
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "name", fname, sizeof(fname)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing ?name=REC_xxxx.wav");
        return ESP_FAIL;
    }

    /* Block directory traversal */
    if (strstr(fname, "..") != NULL || strchr(fname, '/') != NULL || strchr(fname, '\\') != NULL) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid filename");
        return ESP_FAIL;
    }

    char fullpath[128];
    snprintf(fullpath, sizeof(fullpath), BOARD_SD_MOUNT_POINT "/DSP_REC/%s", fname);
    FILE *f = fopen(fullpath, "rb");
    if (!f) {
        httpd_resp_send_404(req);
        return ESP_FAIL;
    }

    char disp[96];
    snprintf(disp, sizeof(disp), "attachment; filename=\"%s\"", fname);
    httpd_resp_set_type(req, "audio/wav");
    httpd_resp_set_hdr(req, "Content-Disposition", disp);
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    char *buf = (char *)malloc(4096);
    if (!buf) {
        fclose(f);
        httpd_resp_send_500(req);
        return ESP_ERR_NO_MEM;
    }

    size_t rd;
    esp_err_t ret = ESP_OK;
    while ((rd = fread(buf, 1, 4096, f)) > 0) {
        ret = httpd_resp_send_chunk(req, buf, (ssize_t)rd);
        if (ret != ESP_OK) break;
    }
    httpd_resp_send_chunk(req, NULL, 0);
    free(buf);
    fclose(f);
    return ret;
}

static esp_err_t ws_handler(httpd_req_t *req)
{
    int fd = httpd_req_to_sockfd(req);
    if (req->method == HTTP_GET) {
        ws_add_client(fd);
        ESP_LOGI(TAG, "WebSocket PC client connected (fd=%d)", fd);
        return ESP_OK;
    }

    httpd_ws_frame_t pkt = {0};
    esp_err_t ret = httpd_ws_recv_frame(req, &pkt, 0);
    if (ret != ESP_OK) {
        ws_remove_client(fd);
        return ret;
    }

    if (pkt.type == HTTPD_WS_TYPE_CLOSE) {
        ws_remove_client(fd);
        return ESP_OK;
    }

    if (pkt.len > 0 && pkt.len < 512) {
        char *payload = (char *)calloc(1, pkt.len + 1);
        if (!payload) return ESP_ERR_NO_MEM;
        pkt.payload = (uint8_t *)payload;
        ret = httpd_ws_recv_frame(req, &pkt, pkt.len);
        if (ret == ESP_OK && pkt.type == HTTPD_WS_TYPE_TEXT && s_ctrl_cb) {
            s_ctrl_cb(payload, s_ctrl_ctx);
        }
        free(payload);
    }
    return ret;
}

static void start_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t ap_cfg = {
        .ap = {
            .ssid = WEB_AP_SSID,
            .ssid_len = strlen(WEB_AP_SSID),
            .channel = 6,
            .password = WEB_AP_PASS,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "SoftAP started: SSID=%s PASS=%s IP=%s", WEB_AP_SSID, WEB_AP_PASS, WEB_AP_IP);
}

esp_err_t web_studio_init(web_ctrl_cb_t ctrl_cb, void *user_ctx)
{
    s_ctrl_cb = ctrl_cb;
    s_ctrl_ctx = user_ctx;
    s_ws_lock = xSemaphoreCreateMutex();

    start_softap();

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets = 7;
    config.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed: %s", esp_err_to_name(err));
        return err;
    }

    const httpd_uri_t uri_index = { .uri = "/", .method = HTTP_GET, .handler = index_get_handler };
    const httpd_uri_t uri_files = { .uri = "/api/files", .method = HTTP_GET, .handler = api_files_handler };
    const httpd_uri_t uri_dl    = { .uri = "/api/download", .method = HTTP_GET, .handler = api_download_handler };
    const httpd_uri_t uri_ws    = {
        .uri = "/ws",
        .method = HTTP_GET,
        .handler = ws_handler,
        .is_websocket = true,
    };

    httpd_register_uri_handler(s_server, &uri_index);
    httpd_register_uri_handler(s_server, &uri_files);
    httpd_register_uri_handler(s_server, &uri_dl);
    httpd_register_uri_handler(s_server, &uri_ws);

    s_ready = true;
    ESP_LOGI(TAG, "Web Studio listening on http://%s", WEB_AP_IP);
    return ESP_OK;
}

typedef struct {
    int fd;
    ws_telemetry_pkt_t pkt;
} ws_async_arg_t;

static void ws_async_send(void *arg)
{
    ws_async_arg_t *a = (ws_async_arg_t *)arg;
    if (!s_server || !a) {
        free(a);
        return;
    }
    httpd_ws_frame_t frame = {
        .final = true,
        .fragmented = false,
        .type = HTTPD_WS_TYPE_BINARY,
        .payload = (uint8_t *)&a->pkt,
        .len = sizeof(a->pkt),
    };
    esp_err_t err = httpd_ws_send_frame_async(s_server, a->fd, &frame);
    if (err != ESP_OK) {
        ws_remove_client(a->fd);
    }
    free(a);
}

void web_studio_broadcast_telemetry(const dsp_params_t *params,
                                    const dsp_telemetry_t *telem,
                                    const ui_sys_status_t *sys)
{
    if (!s_server || !s_ready || !s_ws_lock || !params || !telem || !sys) return;

    int fds[MAX_WS_CLIENTS];
    int n = 0;
    xSemaphoreTake(s_ws_lock, portMAX_DELAY);
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
        if (s_ws_fds[i] >= 0) fds[n++] = s_ws_fds[i];
    }
    xSemaphoreGive(s_ws_lock);
    if (n == 0) return;

    ws_telemetry_pkt_t pkt = {0};
    pkt.magic          = 0x53505344U; /* "DSPS" little-endian */
    pkt.frame_id       = telem->frame_counter;
    pkt.rms_dbfs       = telem->rms_dbfs;
    pkt.peak_dbfs      = telem->peak_dbfs;
    pkt.dominant_hz    = telem->dominant_hz;
    pkt.cutoff_hz      = params->cutoff_hz;
    pkt.filter_q       = params->filter_q;
    pkt.delay_ms       = params->delay_ms;
    pkt.delay_feedback = params->delay_feedback;
    pkt.delay_mix      = params->delay_mix;
    pkt.pitch_deg      = sys->pitch_deg;
    pkt.roll_deg       = sys->roll_deg;
    pkt.pot_norm       = sys->pot_norm;
    pkt.dsp_cpu_us     = telem->dsp_cpu_us;
    pkt.proximity      = sys->proximity;
    pkt.source_mode    = (uint8_t)params->source_mode;
    pkt.filter_type    = (uint8_t)params->filter_type;
    pkt.fx_preset      = (uint8_t)params->fx_preset;
    pkt.synth_wave     = (uint8_t)params->synth_wave;
    pkt.synth_step     = telem->synth_step;

    uint8_t fl = 0;
    if (telem->trigger_locked)   fl |= (1U << 0);
    if (telem->clipping)         fl |= (1U << 1);
    if (params->mute)            fl |= (1U << 2);
    if (sys->is_recording)       fl |= (1U << 3);
    if (sys->sd_mounted)         fl |= (1U << 4);
    if (params->tilt_mod_enable) fl |= (1U << 5);
    if (params->synth_arp_enable)fl |= (1U << 6);
    pkt.flags = fl;

    memcpy(pkt.note_name, telem->note_name, 8);
    memcpy(pkt.scope, telem->scope_wave, sizeof(pkt.scope));
    memcpy(pkt.fft_bins, telem->fft_bins_u8, sizeof(pkt.fft_bins));

    for (int i = 0; i < n; i++) {
        ws_async_arg_t *arg = (ws_async_arg_t *)malloc(sizeof(ws_async_arg_t));
        if (!arg) continue;
        arg->fd = fds[i];
        arg->pkt = pkt;
        if (httpd_queue_work(s_server, ws_async_send, arg) != ESP_OK) {
            free(arg);
        }
    }
}
