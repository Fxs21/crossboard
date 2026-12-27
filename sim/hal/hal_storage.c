/**
 * @file hal_storage.c
 * @brief HAL storage -- host root filesystem snapshot
 */
#include "hal_storage.h"

#include <string.h>
#include <sys/statvfs.h>

void hal_storage_init(void)
{
}

void hal_storage_get_info(hal_storage_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    struct statvfs fs;
    if (statvfs("/", &fs) != 0 || fs.f_blocks == 0 || fs.f_frsize == 0) {
        return;
    }

    out_info->mounted     = 1;
    out_info->type        = HAL_STORAGE_TYPE_HOST;
    out_info->fs_type     = HAL_STORAGE_FS_HOST;
    out_info->total_bytes = (uint64_t)fs.f_blocks * (uint64_t)fs.f_frsize;
    out_info->free_bytes  = (uint64_t)fs.f_bavail * (uint64_t)fs.f_frsize;
}
