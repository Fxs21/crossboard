/**
 * @file  map_frame.h
 * @brief Background map-frame builder for the offline map page
 *
 * The UI thread requests a frame (zoom level + tile-grid origin). A worker
 * thread decodes the tiles for that grid into a back canvas; when the newest
 * request is complete the UI thread takes the finished canvas and swaps it in.
 * The UI thread never reads SD files or decompresses tiles itself.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAP_FRAME_TILE_SIZE  256
#define MAP_FRAME_TILE_BYTES (MAP_FRAME_TILE_SIZE * MAP_FRAME_TILE_SIZE * 2)

#ifdef __cplusplus
extern "C" {
#endif

typedef struct map_frame_loader map_frame_loader_t;

typedef struct {
    int level;
    int32_t origin_x; /**< world pixel x of the frame's top-left tile */
    int32_t origin_y;
    int cols;
    int rows;
    uint8_t *pixels; /**< RGB565 little-endian, cols*256 x rows*256, contiguous */
} map_frame_t;

/**
 * @brief  Create a loader and start its worker thread
 * @param  cols: Maximum tile columns the viewport can span
 * @param  rows: Maximum tile rows the viewport can span
 * @retval NULL on allocation or thread-creation failure
 */
map_frame_loader_t *map_frame_loader_create(int cols, int rows);

/**
 * @brief  Stop the worker thread and wait for it to exit, then release buffers
 * @note   UI thread only. Blocks briefly while the worker finishes its current tile.
 */
void map_frame_loader_destroy(map_frame_loader_t *loader);

/**
 * @brief  Request a new frame; a newer request replaces any older pending one
 * @note   UI thread only
 */
void map_frame_loader_request(map_frame_loader_t *loader, int level, int32_t origin_x,
                              int32_t origin_y);

/**
 * @brief  True while the newest request has not been delivered to the UI yet
 * @note   UI thread only
 */
bool map_frame_loader_pending(map_frame_loader_t *loader);

/**
 * @brief  Take the finished canvas for the newest request, if ready
 * @param  out: Filled with level/origin/grid size and the finished RGB565 pixels
 * @retval true if a frame was taken and the front/back buffers were swapped
 * @note   UI thread only. The returned buffer stays valid until the next
 *         successful map_frame_loader_take() call.
 */
bool map_frame_loader_take(map_frame_loader_t *loader, map_frame_t *out);

#ifdef __cplusplus
}
#endif
