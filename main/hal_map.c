#include "hal_map.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "log.h"
#include "map_bin_decode.h"

#define TAG            "hal_map"
#define MAP_ROOT       "/sdcard/MAP"
#define MAP_PATH_CHARS 256

static bool s_available;
static bool s_wgs84 = true;

void hal_map_init(void)
{
    s_available = false;

    struct stat st;
    if (stat(MAP_ROOT, &st) != 0 || !S_ISDIR(st.st_mode)) {
        LOG_W(TAG, "map directory not found: %s", MAP_ROOT);
        return;
    }

    s_available = true;
    LOG_I(TAG, "map directory: %s (%s)", MAP_ROOT, s_wgs84 ? "WGS84" : "GCJ02");
}

void hal_map_get_info(hal_map_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));
    out_info->available = s_available ? 1 : 0;
    out_info->wgs84     = s_wgs84 ? 1 : 0;
}

bool hal_map_get_tile_path(int level, uint32_t tile_x, uint32_t tile_y, char *out_path,
                           size_t out_size)
{
    if (!s_available || out_path == NULL || out_size == 0) {
        return false;
    }

    char plain[MAP_PATH_CHARS];
    int written = snprintf(plain, sizeof(plain), "%s/%d/%u/%u.bin", MAP_ROOT, level,
                           (unsigned)tile_x, (unsigned)tile_y);
    if (written < 0 || (size_t)written >= sizeof(plain)) {
        return false;
    }

    struct stat st;
    if (stat(plain, &st) != 0 || !S_ISREG(st.st_mode)) {
        return false;
    }

    written = snprintf(out_path, out_size, "A:%s", plain);
    return written >= 0 && (size_t)written < out_size;
}

bool hal_map_decode_tile(int level, uint32_t tile_x, uint32_t tile_y, void *out_pixels,
                         size_t out_size)
{
    if (!s_available || out_pixels == NULL || out_size == 0) {
        return false;
    }

    char path[MAP_PATH_CHARS];
    int written = snprintf(path, sizeof(path), "%s/%d/%u/%u.bin", MAP_ROOT, level, (unsigned)tile_x,
                           (unsigned)tile_y);
    if (written < 0 || (size_t)written >= sizeof(path)) {
        return false;
    }
    return map_bin_decode_file_rgb565(path, out_pixels, out_size);
}
