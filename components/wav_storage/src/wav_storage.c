#include "wav_storage.h"
#include "board_pins.h"
#include "bsp_sdcard.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "wav_storage";

#define REC_DIR_PATH        BOARD_SD_MOUNT_POINT "/DSP_REC"
#define REC_RING_BYTES      (256 * 1024)  /* 256 KB PSRAM buffer (~2.0 sec @ 32kHz stereo) */
#define REC_WRITE_CHUNK     (8 * 1024)

typedef struct __attribute__((packed)) {
    char     riff[4];        /* "RIFF" */
    uint32_t file_size_m8;
    char     wave[4];        /* "WAVE" */
    char     fmt[4];         /* "fmt " */
    uint32_t fmt_size;       /* 16 */
    uint16_t audio_fmt;      /* 1 = PCM */
    uint16_t channels;       /* 2 = stereo */
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char     data[4];        /* "data" */
    uint32_t data_bytes;
} wav_header_t;

static uint8_t  *s_ring = NULL;
static volatile size_t s_wr_pos = 0;
static volatile size_t s_rd_pos = 0;
static volatile bool   s_rec_active = false;
static volatile bool   s_stop_req   = false;
static uint32_t  s_sample_rate = 32000;
static uint32_t  s_data_bytes  = 0;
static FILE     *s_rec_file    = NULL;
static char      s_cur_name[32] = {0};

static void make_wav_header(wav_header_t *h, uint32_t sr, uint32_t data_len)
{
    memcpy(h->riff, "RIFF", 4);
    h->file_size_m8 = data_len + 36;
    memcpy(h->wave, "WAVE", 4);
    memcpy(h->fmt,  "fmt ", 4);
    h->fmt_size        = 16;
    h->audio_fmt       = 1;
    h->channels        = 2;
    h->sample_rate     = sr;
    h->bits_per_sample = 16;
    h->block_align     = 4;
    h->byte_rate       = sr * 4;
    memcpy(h->data, "data", 4);
    h->data_bytes      = data_len;
}

static size_t ring_avail(void)
{
    size_t w = s_wr_pos;
    size_t r = s_rd_pos;
    return (w >= r) ? (w - r) : (REC_RING_BYTES - r + w);
}

static void wav_writer_task(void *arg)
{
    (void)arg;
    uint8_t *chunk = (uint8_t *)heap_caps_malloc(REC_WRITE_CHUNK, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!chunk) {
        chunk = (uint8_t *)malloc(REC_WRITE_CHUNK);
    }

    while (1) {
        if (s_rec_file != NULL && (ring_avail() >= REC_WRITE_CHUNK || (s_stop_req && ring_avail() > 0))) {
            size_t to_write = ring_avail();
            if (to_write > REC_WRITE_CHUNK) to_write = REC_WRITE_CHUNK;

            size_t r = s_rd_pos;
            size_t first = REC_RING_BYTES - r;
            if (first > to_write) first = to_write;
            memcpy(chunk, &s_ring[r], first);
            if (to_write > first) {
                memcpy(&chunk[first], s_ring, to_write - first);
            }
            s_rd_pos = (r + to_write) % REC_RING_BYTES;

            size_t written = fwrite(chunk, 1, to_write, s_rec_file);
            s_data_bytes += (uint32_t)written;
        } else if (s_rec_file != NULL && s_stop_req && ring_avail() == 0) {
            /* Finalize WAV header */
            wav_header_t hdr;
            make_wav_header(&hdr, s_sample_rate, s_data_bytes);
            fseek(s_rec_file, 0, SEEK_SET);
            fwrite(&hdr, 1, sizeof(hdr), s_rec_file);
            fflush(s_rec_file);
            fclose(s_rec_file);
            s_rec_file = NULL;
            s_stop_req = false;
            ESP_LOGI(TAG, "Saved %s (%lu bytes, %lu s)",
                     s_cur_name, (unsigned long)s_data_bytes,
                     (unsigned long)(s_data_bytes / (s_sample_rate * 4)));
        } else {
            vTaskDelay(pdMS_TO_TICKS(15));
        }
    }
}

esp_err_t wav_storage_init(uint32_t sample_rate_hz)
{
    s_sample_rate = sample_rate_hz;
    s_ring = (uint8_t *)heap_caps_malloc(REC_RING_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_ring) {
        s_ring = (uint8_t *)malloc(64 * 1024);
        if (!s_ring) return ESP_ERR_NO_MEM;
    }
    xTaskCreatePinnedToCore(wav_writer_task, "wav_writer", 4096, NULL, 5, NULL, 0);
    return ESP_OK;
}

esp_err_t wav_recorder_start(char *out_filename, size_t max_len)
{
    if (!bsp_sdcard_is_mounted()) return ESP_ERR_INVALID_STATE;
    if (s_rec_active || s_rec_file != NULL) return ESP_ERR_INVALID_STATE;

    mkdir(REC_DIR_PATH, 0775);

    /* Find next available REC_0001.wav .. REC_9999.wav */
    char fullpath[96];
    int idx = 1;
    for (; idx <= 9999; idx++) {
        snprintf(s_cur_name, sizeof(s_cur_name), "REC_%04d.wav", idx);
        snprintf(fullpath, sizeof(fullpath), "%s/%s", REC_DIR_PATH, s_cur_name);
        struct stat st;
        if (stat(fullpath, &st) != 0) break;
    }

    FILE *f = fopen(fullpath, "wb");
    if (!f) {
        ESP_LOGE(TAG, "Failed to open %s for writing", fullpath);
        return ESP_FAIL;
    }

    wav_header_t hdr;
    make_wav_header(&hdr, s_sample_rate, 0);
    fwrite(&hdr, 1, sizeof(hdr), f);

    s_wr_pos = 0;
    s_rd_pos = 0;
    s_data_bytes = 0;
    s_stop_req = false;
    s_rec_file = f;
    s_rec_active = true;

    if (out_filename && max_len > 0) {
        snprintf(out_filename, max_len, "%s", s_cur_name);
    }
    ESP_LOGI(TAG, "Recording started: %s", fullpath);
    return ESP_OK;
}

esp_err_t wav_recorder_stop(void)
{
    if (!s_rec_active) return ESP_OK;
    s_rec_active = false;
    s_stop_req = true;
    return ESP_OK;
}

void wav_recorder_push_pcm(const int16_t *stereo_pcm, size_t stereo_frames)
{
    if (!s_rec_active || !s_ring || !stereo_pcm) return;

    size_t bytes = stereo_frames * 2 * sizeof(int16_t);
    size_t free_space = REC_RING_BYTES - 1 - ring_avail();
    if (bytes > free_space) {
        return; /* Drop gracefully rather than blocking Core 1 real-time I2S DMA */
    }

    size_t w = s_wr_pos;
    size_t first = REC_RING_BYTES - w;
    if (first > bytes) first = bytes;
    memcpy(&s_ring[w], stereo_pcm, first);
    if (bytes > first) {
        memcpy(s_ring, ((const uint8_t *)stereo_pcm) + first, bytes - first);
    }
    s_wr_pos = (w + bytes) % REC_RING_BYTES;
}

bool wav_recorder_is_active(void)
{
    return s_rec_active;
}

uint32_t wav_recorder_get_seconds(void)
{
    if (s_sample_rate == 0) return 0;
    return s_data_bytes / (s_sample_rate * 4);
}

void wav_recorder_get_filename(char *out, size_t max_len)
{
    if (out && max_len > 0) {
        snprintf(out, max_len, "%s", s_cur_name);
    }
}

size_t wav_storage_list_json(char *buf, size_t buf_size)
{
    if (!buf || buf_size < 16) return 0;
    if (!bsp_sdcard_is_mounted()) {
        return (size_t)snprintf(buf, buf_size, "{\"mounted\":false,\"files\":[]}");
    }

    size_t pos = (size_t)snprintf(buf, buf_size, "{\"mounted\":true,\"files\":[");
    DIR *dir = opendir(REC_DIR_PATH);
    bool first = true;
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL) {
            if (strstr(ent->d_name, ".wav") == NULL && strstr(ent->d_name, ".WAV") == NULL) {
                continue;
            }
            char fpath[300];
            snprintf(fpath, sizeof(fpath), "%s/%.127s", REC_DIR_PATH, ent->d_name);
            struct stat st;
            uint32_t sz = (stat(fpath, &st) == 0) ? (uint32_t)st.st_size : 0;

            if (pos + 96 >= buf_size) break;
            pos += (size_t)snprintf(&buf[pos], buf_size - pos,
                                    "%s{\"name\":\"%s\",\"size\":%lu}",
                                    first ? "" : ",", ent->d_name, (unsigned long)sz);
            first = false;
        }
        closedir(dir);
    }
    pos += (size_t)snprintf(&buf[pos], buf_size - pos, "]}");
    return pos;
}
