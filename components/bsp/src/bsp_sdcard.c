#include "bsp_sdcard.h"
#include "bsp_lcd.h"
#include "board_pins.h"

#include <sys/stat.h>
#include "driver/sdspi_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "ff.h"

static const char *TAG = "bsp_sdcard";
static sdmmc_card_t *s_card = NULL;
static bool s_mounted = false;

esp_err_t bsp_sdcard_mount(void)
{
    if (s_mounted) return ESP_OK;

    esp_err_t err = bsp_spi2_init();
    if (err != ESP_OK) return err;

    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files = 6,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = BOARD_SPI_HOST;
    host.max_freq_khz = 16000; /* Safe frequency when sharing SPI2 with 40MHz LCD */

    sdspi_device_config_t slot_cfg = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_cfg.gpio_cs = BOARD_SD_CS_GPIO;
    slot_cfg.host_id = BOARD_SPI_HOST;

    err = esp_vfs_fat_sdspi_mount(BOARD_SD_MOUNT_POINT, &host, &slot_cfg, &mount_cfg, &s_card);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "TF Card not mounted (%s) - running without SD storage", esp_err_to_name(err));
        s_card = NULL;
        s_mounted = false;
        return err;
    }

    s_mounted = true;
    mkdir(BOARD_SD_MOUNT_POINT "/DSP_REC", 0775);
    ESP_LOGI(TAG, "TF Card mounted at %s (size=%llu MB)",
             BOARD_SD_MOUNT_POINT,
             ((uint64_t)s_card->csd.capacity * s_card->csd.sector_size) / (1024ULL * 1024ULL));
    return ESP_OK;
}

void bsp_sdcard_unmount(void)
{
    if (!s_mounted) return;
    esp_vfs_fat_sdcard_unmount(BOARD_SD_MOUNT_POINT, s_card);
    s_card = NULL;
    s_mounted = false;
}

bool bsp_sdcard_is_mounted(void)
{
    return s_mounted;
}

bool bsp_sdcard_get_space_mb(uint32_t *total_mb, uint32_t *free_mb)
{
    if (!s_mounted) return false;
    FATFS *fs = NULL;
    DWORD free_clust = 0;
    if (f_getfree("0:", &free_clust, &fs) != FR_OK || fs == NULL) {
        return false;
    }
    uint64_t total_bytes = (uint64_t)(fs->n_fatent - 2) * fs->csize * fs->ssize;
    uint64_t free_bytes  = (uint64_t)free_clust * fs->csize * fs->ssize;
    if (total_mb) *total_mb = (uint32_t)(total_bytes / (1024ULL * 1024ULL));
    if (free_mb)  *free_mb  = (uint32_t)(free_bytes  / (1024ULL * 1024ULL));
    return true;
}
