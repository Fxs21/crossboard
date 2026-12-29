/**
 * @file  hal_map.h
 * @brief HAL abstraction for offline map tile storage
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Offline map storage capability and coordinate system
 *
 * available is non-zero when map tile lookup is usable. wgs84 selects the
 * source tile coordinate system: non-zero means tiles use WGS84, zero means
 * tiles use GCJ-02 and WGS84 GPS positions are transformed automatically.
 * The board backend reads /sdcard/MAP; a board without map support reports unavailable.
 */
typedef struct {
    uint8_t available;
    uint8_t wgs84;
} hal_map_info_t;

/**
 * @brief  Initialize the HAL map module
 */
void hal_map_init(void);

/**
 * @brief  Get offline map storage capability
 * @param  out_info: Output structure filled with map capability
 */
void hal_map_get_info(hal_map_info_t *out_info);

/**
 * @brief  Resolve a map tile to a path usable by the LVGL image decoder
 * @param  level: Zoom level, 0..18
 * @param  tile_x: Tile column in the X-Track map layout
 * @param  tile_y: Tile row in the X-Track map layout
 * @param  out_path: Output buffer for the tile path
 * @param  out_size: Size of the output buffer
 * @retval true if the tile exists and the path fits in the buffer
 */
bool hal_map_get_tile_path(int level, uint32_t tile_x, uint32_t tile_y, char *out_path,
                           size_t out_size);

/**
 * @brief  Decode one map tile into caller-provided RGB565 pixels
 * @param  level: Zoom level, 0..18
 * @param  tile_x: Tile column
 * @param  tile_y: Tile row
 * @param  out_pixels: Output buffer, receives 256x256 little-endian RGB565 pixels
 * @param  out_size: Size of out_pixels in bytes, must be at least 256*256*2
 * @retval true if the tile exists and was decoded
 * @note   Safe to call from a worker thread. Does not touch LVGL state.
 */
bool hal_map_decode_tile(int level, uint32_t tile_x, uint32_t tile_y, void *out_pixels,
                         size_t out_size);

#ifdef __cplusplus
}
#endif
