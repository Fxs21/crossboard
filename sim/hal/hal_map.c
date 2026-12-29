/**
 * @file hal_map.c
 * @brief HAL map -- host filesystem LVGL map tiles
 *
 * The simulator reads LVGL binary tiles (.bin) from SIM_MAP_DIR or, by
 * default, from map/wuhan-level18 relative to the repository root. The tile
 * layout is <root>/<level>/<tileX>/<tileY>.bin, the same as the board's
 * /sdcard/MAP. Tiles are treated as WGS84 by default; SIM_MAP_WGS84=0 selects
 * GCJ-02 instead.
 */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif

#include "hal_map.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "log.h"
#include "map_bin_decode.h"

#define TAG             "hal_map"
#define SIM_MAP_DIR_MAX 384
#define MAYBE_SLASH(c)  ((c) == '/' || (c) == '\\')

static char s_map_dir[SIM_MAP_DIR_MAX];
static bool s_available;
static bool s_wgs84;

static bool env_is_false(const char *name)
{
    const char *value = getenv(name);
    return value != NULL && value[0] == '0';
}

static void trim_trailing_separators(char *path)
{
    size_t length = strlen(path);
    while (length > 1 && MAYBE_SLASH(path[length - 1])) {
        path[--length] = '\0';
    }
}

void hal_map_init(void)
{
    memset(s_map_dir, 0, sizeof(s_map_dir));
    s_available = false;
    s_wgs84     = !env_is_false("SIM_MAP_WGS84");

    const char *configured  = getenv("SIM_MAP_DIR");
    const char *default_dir = "map/wuhan-level18";
    const char *root = configured != NULL && configured[0] != '\0' ? configured : default_dir;

    int written = snprintf(s_map_dir, sizeof(s_map_dir), "%s", root);
    if (written < 0 || (size_t)written >= sizeof(s_map_dir)) {
        LOG_W(TAG, "map directory path is too long: %s", root);
        return;
    }
    trim_trailing_separators(s_map_dir);

    struct stat st;
    if (stat(s_map_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        LOG_W(TAG, "map directory not found: %s (set SIM_MAP_DIR)", s_map_dir);
        return;
    }

    s_available = true;
    LOG_I(TAG, "map directory: %s (%s)", s_map_dir, s_wgs84 ? "WGS84" : "GCJ02");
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

    char plain[512];
    int written = snprintf(plain, sizeof(plain), "%s/%d/%u/%u.bin", s_map_dir, level,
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

    char path[512];
    int written = snprintf(path, sizeof(path), "%s/%d/%u/%u.bin", s_map_dir, level,
                           (unsigned)tile_x, (unsigned)tile_y);
    if (written < 0 || (size_t)written >= sizeof(path)) {
        return false;
    }
    return map_bin_decode_file_rgb565(path, out_pixels, out_size);
}
