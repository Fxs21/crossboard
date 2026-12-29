#include "map_frame.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "hal/hal_map.h"
#include "hal/hal_thread.h"
#include "log.h"
#include "map_bin_decode.h"

#define TAG                    "map_frame"
#define MAP_FRAME_IDLE_MS      5
#define MAP_FRAME_WAIT_MS      2
#define MAP_FRAME_YIELD_TILES  2
#define MAP_FRAME_BUFFER_COUNT 2
#define MAP_FRAME_PIXEL_BYTES  2
#define MAP_FRAME_MAX_GRID     8
#define MAP_FRAME_WORKER_STACK 6144
#define MAP_FRAME_BYTES_PER_KB 1024u
#define MAP_FRAME_ROW_BYTES    (MAP_FRAME_TILE_SIZE * MAP_FRAME_PIXEL_BYTES)

struct map_frame_loader {
    int cols;
    int rows;
    uint32_t canvas_w;
    uint32_t canvas_h;
    size_t stride_bytes;
    size_t canvas_bytes;

    uint8_t *buffers[MAP_FRAME_BUFFER_COUNT];
    uint8_t *scratch;

    atomic_int front; /**< index of the buffer currently displayed by the UI */
    atomic_int quit;
    atomic_int req_gen;    /**< latest request generation (UI -> worker) */
    atomic_int taken_gen;  /**< generation consumed by UI */
    atomic_int result_gen; /**< generation of the frame ready in back buffer, 0 = none */
    hal_thread_t worker;
    atomic_flag lock; /**< guards req_level/req_origin and req_gen pairing */

    int req_level;
    int32_t req_origin_x;
    int32_t req_origin_y;

    /* Written by the worker before publishing result_gen. */
    int result_level;
    int32_t result_origin_x;
    int32_t result_origin_y;
};

static void loader_lock(map_frame_loader_t *loader)
{
    while (atomic_flag_test_and_set_explicit(&loader->lock, memory_order_acquire)) {
    }
}

static void loader_unlock(map_frame_loader_t *loader)
{
    atomic_flag_clear_explicit(&loader->lock, memory_order_release);
}

static bool frame_is_stale(map_frame_loader_t *loader, int request_gen)
{
    return atomic_load_explicit(&loader->quit, memory_order_acquire) ||
           atomic_load_explicit(&loader->req_gen, memory_order_acquire) != request_gen;
}

static void build_frame(map_frame_loader_t *loader, int level, int32_t origin_x, int32_t origin_y,
                        int request_gen)
{
    const int front     = atomic_load_explicit(&loader->front, memory_order_acquire);
    uint8_t *back       = loader->buffers[1 - front];
    const size_t stride = loader->stride_bytes;
    int decoded         = 0;

    for (int row = 0; row < loader->rows; row++) {
        for (int col = 0; col < loader->cols; col++) {
            if (frame_is_stale(loader, request_gen)) {
                return;
            }

            const int32_t tile_x = origin_x / MAP_FRAME_TILE_SIZE + col;
            const int32_t tile_y = origin_y / MAP_FRAME_TILE_SIZE + row;
            const bool ok        = tile_x >= 0 && tile_y >= 0 &&
                            hal_map_decode_tile(level, (uint32_t)tile_x, (uint32_t)tile_y,
                                                loader->scratch, MAP_FRAME_TILE_BYTES);
            if (!ok) {
                /* Missing or broken tile: leave a visible hole so the user can
                 * tell the map data does not cover this cell. */
                memset(loader->scratch, 0xFF, MAP_FRAME_TILE_BYTES);
            }

            for (uint32_t y = 0; y < MAP_FRAME_TILE_SIZE; y++) {
                const size_t dst_row = (size_t)row * MAP_FRAME_TILE_SIZE + y;
                memcpy(back + dst_row * stride + (size_t)col * MAP_FRAME_ROW_BYTES,
                       loader->scratch + (size_t)y * MAP_FRAME_ROW_BYTES, MAP_FRAME_ROW_BYTES);
            }

            decoded++;
            if (decoded % MAP_FRAME_YIELD_TILES == 0) {
                /* Yield so the UI task keeps rendering the spinner. */
                hal_thread_delay_ms(1);
            }
        }
    }
}

static void worker_entry(void *arg)
{
    map_frame_loader_t *loader = (map_frame_loader_t *)arg;

    for (;;) {
        if (atomic_load_explicit(&loader->quit, memory_order_acquire)) {
            break;
        }

        /* A result that the UI has not consumed yet stays in the back buffer. */
        if (atomic_load_explicit(&loader->result_gen, memory_order_acquire) != 0) {
            hal_thread_delay_ms(MAP_FRAME_WAIT_MS);
            continue;
        }

        loader_lock(loader);
        const int request_gen  = atomic_load_explicit(&loader->req_gen, memory_order_acquire);
        const int level        = loader->req_level;
        const int32_t origin_x = loader->req_origin_x;
        const int32_t origin_y = loader->req_origin_y;
        loader_unlock(loader);

        const int taken_gen = atomic_load_explicit(&loader->taken_gen, memory_order_acquire);
        if (request_gen == taken_gen) {
            hal_thread_delay_ms(MAP_FRAME_IDLE_MS);
            continue;
        }

        build_frame(loader, level, origin_x, origin_y, request_gen);
        if (frame_is_stale(loader, request_gen)) {
            continue;
        }

        loader->result_level    = level;
        loader->result_origin_x = origin_x;
        loader->result_origin_y = origin_y;
        atomic_store_explicit(&loader->result_gen, request_gen, memory_order_release);
    }
}

static void loader_buffers_free(map_frame_loader_t *loader)
{
    for (int i = 0; i < MAP_FRAME_BUFFER_COUNT; i++) {
        free(loader->buffers[i]);
    }
    free(loader->scratch);
}

static bool loader_buffers_alloc(map_frame_loader_t *loader)
{
    for (int i = 0; i < MAP_FRAME_BUFFER_COUNT; i++) {
        loader->buffers[i] = (uint8_t *)malloc(loader->canvas_bytes);
        if (loader->buffers[i] == NULL) {
            return false;
        }
    }
    loader->scratch = (uint8_t *)malloc(MAP_FRAME_TILE_BYTES);
    return loader->scratch != NULL;
}

map_frame_loader_t *map_frame_loader_create(int cols, int rows)
{
    if (cols <= 0 || rows <= 0 || cols > MAP_FRAME_MAX_GRID || rows > MAP_FRAME_MAX_GRID) {
        return NULL;
    }

    map_frame_loader_t *loader = (map_frame_loader_t *)calloc(1, sizeof(*loader));
    if (loader == NULL) {
        return NULL;
    }

    loader->cols         = cols;
    loader->rows         = rows;
    loader->canvas_w     = (uint32_t)cols * MAP_FRAME_TILE_SIZE;
    loader->canvas_h     = (uint32_t)rows * MAP_FRAME_TILE_SIZE;
    loader->stride_bytes = (size_t)loader->canvas_w * MAP_FRAME_PIXEL_BYTES;
    loader->canvas_bytes = loader->stride_bytes * loader->canvas_h;

    if (!loader_buffers_alloc(loader)) {
        LOG_E(TAG, "cannot allocate map frame buffers (%ux%u)", (unsigned)loader->canvas_w,
              (unsigned)loader->canvas_h);
        loader_buffers_free(loader);
        free(loader);
        return NULL;
    }

    atomic_init(&loader->front, 0);
    atomic_init(&loader->quit, 0);
    atomic_init(&loader->req_gen, 0);
    atomic_init(&loader->taken_gen, 0);
    atomic_init(&loader->result_gen, 0);
    atomic_flag_clear(&loader->lock);

    loader->worker = hal_thread_start(worker_entry, loader, "map_frame", MAP_FRAME_WORKER_STACK);
    if (loader->worker == NULL) {
        LOG_E(TAG, "cannot start map frame worker");
        loader_buffers_free(loader);
        free(loader);
        return NULL;
    }

    LOG_I(TAG, "loader started: grid %dx%d canvas %ux%u (%u KB per buffer)", cols, rows,
          (unsigned)loader->canvas_w, (unsigned)loader->canvas_h,
          (unsigned)(loader->canvas_bytes / MAP_FRAME_BYTES_PER_KB));
    return loader;
}

void map_frame_loader_destroy(map_frame_loader_t *loader)
{
    if (loader == NULL) {
        return;
    }
    /* Ask the worker to stop, then join before releasing its buffers. */
    atomic_store_explicit(&loader->quit, 1, memory_order_release);
    hal_thread_join(loader->worker);
    loader_buffers_free(loader);
    free(loader);
}

void map_frame_loader_request(map_frame_loader_t *loader, int level, int32_t origin_x,
                              int32_t origin_y)
{
    if (loader == NULL) {
        return;
    }
    loader_lock(loader);
    loader->req_level    = level;
    loader->req_origin_x = origin_x;
    loader->req_origin_y = origin_y;
    const int next       = atomic_load_explicit(&loader->req_gen, memory_order_relaxed) + 1;
    atomic_store_explicit(&loader->req_gen, next, memory_order_release);
    loader_unlock(loader);
}

bool map_frame_loader_pending(map_frame_loader_t *loader)
{
    if (loader == NULL) {
        return false;
    }
    const int req   = atomic_load_explicit(&loader->req_gen, memory_order_acquire);
    const int taken = atomic_load_explicit(&loader->taken_gen, memory_order_acquire);
    return req != taken;
}

bool map_frame_loader_take(map_frame_loader_t *loader, map_frame_t *out)
{
    if (loader == NULL || out == NULL) {
        return false;
    }

    const int ready = atomic_load_explicit(&loader->result_gen, memory_order_acquire);
    if (ready == 0) {
        return false;
    }

    const int request = atomic_load_explicit(&loader->req_gen, memory_order_acquire);
    if (ready != request) {
        /* Superseded while we were busy with a newer request: drop it. */
        atomic_store_explicit(&loader->taken_gen, ready, memory_order_release);
        atomic_store_explicit(&loader->result_gen, 0, memory_order_release);
        return false;
    }

    const int front = atomic_load_explicit(&loader->front, memory_order_acquire);
    atomic_store_explicit(&loader->front, 1 - front, memory_order_release);
    /* Mark the result consumed before releasing the back buffer so the worker
     * cannot start rebuilding the same request in between. */
    atomic_store_explicit(&loader->taken_gen, ready, memory_order_release);
    atomic_store_explicit(&loader->result_gen, 0, memory_order_release);

    out->level    = loader->result_level;
    out->origin_x = loader->result_origin_x;
    out->origin_y = loader->result_origin_y;
    out->cols     = loader->cols;
    out->rows     = loader->rows;
    out->pixels   = loader->buffers[1 - front];
    return true;
}
