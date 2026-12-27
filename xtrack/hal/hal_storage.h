/**
 * @file  hal_storage.h
 * @brief HAL abstraction for removable storage
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HAL_STORAGE_TYPE_UNKNOWN = 0,
    HAL_STORAGE_TYPE_SDSC,
    HAL_STORAGE_TYPE_SDHC,
    HAL_STORAGE_TYPE_SDXC,
    HAL_STORAGE_TYPE_MMC,
    HAL_STORAGE_TYPE_SDIO,
    HAL_STORAGE_TYPE_HOST,
} hal_storage_type_t;

typedef enum {
    HAL_STORAGE_FS_UNKNOWN = 0,
    HAL_STORAGE_FS_FATFS,
    HAL_STORAGE_FS_HOST,
} hal_storage_fs_t;

/**
 * @brief  Storage snapshot
 *
 * Values are valid only while mounted is non-zero. The simulator exposes the
 * host filesystem as HAL_STORAGE_TYPE_HOST; a board without a mounted card
 * reports mounted=0.
 */
typedef struct {
    uint8_t mounted;
    hal_storage_type_t type;
    hal_storage_fs_t fs_type;
    uint64_t total_bytes;
    uint64_t free_bytes;
} hal_storage_info_t;

/**
 * @brief  Initialize the HAL storage module
 */
void hal_storage_init(void);

/**
 * @brief  Get current storage information
 * @param  out_info: Output structure filled with current storage data
 */
void hal_storage_get_info(hal_storage_info_t *out_info);

#ifdef __cplusplus
}
#endif
