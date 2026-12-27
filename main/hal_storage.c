#include "hal_storage.h"

#include <string.h>

#include "bsp_sdcard.h"
#include "esp_log.h"

static const char *TAG         = "hal_storage";
static const char *MOUNT_POINT = "/sdcard";

static bsp_sdcard_handle_t s_card;

static hal_storage_type_t map_type(bsp_sdcard_type_t type)
{
    switch (type) {
    case BSP_SDCARD_TYPE_SDSC:
        return HAL_STORAGE_TYPE_SDSC;
    case BSP_SDCARD_TYPE_SDHC:
        return HAL_STORAGE_TYPE_SDHC;
    case BSP_SDCARD_TYPE_SDXC:
        return HAL_STORAGE_TYPE_SDXC;
    case BSP_SDCARD_TYPE_MMC:
        return HAL_STORAGE_TYPE_MMC;
    case BSP_SDCARD_TYPE_SDIO:
        return HAL_STORAGE_TYPE_SDIO;
    default:
        return HAL_STORAGE_TYPE_UNKNOWN;
    }
}

void hal_storage_init(void)
{
    if (s_card != NULL) {
        return;
    }

    const bsp_sdcard_desc_t *desc = bsp_sdcard_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no SD card interface on this board");
        return;
    }

    esp_err_t ret = bsp_sdcard_open(&s_card);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SD open failed: %s", esp_err_to_name(ret));
        s_card = NULL;
        return;
    }

    ret = bsp_sdcard_mount(s_card, MOUNT_POINT);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "SD mount failed: %s", esp_err_to_name(ret));
        (void)bsp_sdcard_close(s_card);
        s_card = NULL;
        return;
    }
    ESP_LOGI(TAG, "SD mounted at %s", MOUNT_POINT);
}

void hal_storage_get_info(hal_storage_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (s_card == NULL) {
        return;
    }

    bsp_sdcard_info_t card_info;
    if (bsp_sdcard_get_info(s_card, &card_info) != ESP_OK || !card_info.mounted) {
        return;
    }

    bsp_sdcard_fs_info_t fs_info;
    if (bsp_sdcard_get_fs_info(s_card, &fs_info) != ESP_OK || !fs_info.mounted) {
        return;
    }

    out_info->mounted     = 1;
    out_info->type        = map_type(card_info.type);
    out_info->fs_type     = HAL_STORAGE_FS_FATFS;
    out_info->total_bytes = fs_info.total_bytes;
    out_info->free_bytes  = fs_info.free_bytes;
}
