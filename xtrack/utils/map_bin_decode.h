/**
 * @file  map_bin_decode.h
 * @brief Decode one LVGL binary map tile (RGB565 + LZ4, 256x256)
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAP_BIN_TILE_SIZE  256
#define MAP_BIN_TILE_BYTES (MAP_BIN_TILE_SIZE * MAP_BIN_TILE_SIZE * 2)

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Read and decode one .bin tile written by tools/convert_map_tiles.py
 * @param  path: Host or VFS path of the .bin file
 * @param  out_pixels: Output buffer, receives 256x256 RGB565 little-endian pixels
 * @param  out_size: Size of out_pixels in bytes, must be at least MAP_BIN_TILE_BYTES
 * @retval true on success; false if the file is missing, malformed or cannot decode
 * @note   Format: 12-byte lv_image_header_t + 12-byte compression header + LZ4 block.
 *         Uses LVGL's bundled LZ4_decompress_safe (LV_USE_LZ4_INTERNAL must be on).
 */
bool map_bin_decode_file_rgb565(const char *path, void *out_pixels, size_t out_size);

#ifdef __cplusplus
}
#endif
