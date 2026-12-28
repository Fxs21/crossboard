#include "hal_map.h"

#include <string.h>

void hal_map_init(void)
{
    /* Board-side map tile loading is not enabled yet. */
}

void hal_map_get_info(hal_map_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));
}

bool hal_map_get_tile_path(int level, uint32_t tile_x, uint32_t tile_y, char *out_path,
                           size_t out_size)
{
    (void)level;
    (void)tile_x;
    (void)tile_y;
    (void)out_path;
    (void)out_size;
    return false;
}
