/**
 * @file  track_store.h
 * @brief Dynamic track storage with sampling and a memory budget
 *
 * Points are stored in map pixels at TRACK_STORE_LEVEL. The backing array
 * grows as needed up to the configured byte budget. Once the budget is
 * reached, the oldest point is overwritten so the newest track stays
 * continuous. The store owns its memory and must be released with
 * track_store_deinit().
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TRACK_STORE_LEVEL                18
#define TRACK_STORE_SAMPLE_DISTANCE_PX   2
#define TRACK_STORE_DEFAULT_MAX_BYTES    (256u * 1024u)
#define TRACK_STORE_INITIAL_CAPACITY     64u

typedef struct track_store_point_t track_store_point_t;

struct track_store_point_t {
    int32_t x;
    int32_t y;
};

typedef struct track_store_t track_store_t;

struct track_store_t {
    track_store_point_t *points; /**< Live point storage, NULL until first point */
    size_t capacity;       /**< Number of slots in points */
    size_t head;           /**< Index of the oldest live point */
    size_t count;          /**< Number of live points */
    size_t max_points;     /**< Capacity allowed by the memory budget */
    uint32_t version;      /**< Increments whenever live points change */
    bool has_last;         /**< Sampling anchor is valid */
    int32_t last_x;        /**< Last accepted X, at TRACK_STORE_LEVEL */
    int32_t last_y;        /**< Last accepted Y, at TRACK_STORE_LEVEL */
};

/**
 * @brief  Initialize an empty track store
 * @param  store: Store to initialize
 * @param  max_bytes: Maximum memory budget for point storage
 * @retval None
 * @note   No allocation is done until the first point is pushed.
 */
void track_store_init(track_store_t *store, size_t max_bytes);

/**
 * @brief  Release the storage owned by a track store
 * @param  store: Store to deinitialize
 * @retval None
 */
void track_store_deinit(track_store_t *store);

/**
 * @brief  Clear all live points while keeping the current allocation
 * @param  store: Store to reset
 * @retval None
 */
void track_store_reset(track_store_t *store);

/**
 * @brief  Append a point if it moved at least the sampling threshold
 * @param  store: Store to update
 * @param  x: Map pixel X at TRACK_STORE_LEVEL
 * @param  y: Map pixel Y at TRACK_STORE_LEVEL
 * @retval None
 */
void track_store_push(track_store_t *store, int32_t x, int32_t y);

/**
 * @brief  Get a live point in chronological order
 * @param  store: Store to read
 * @param  index: Zero-based index, oldest point first
 * @param  out_point: Receives the point
 * @retval true when index is valid, false otherwise
 */
bool track_store_at(const track_store_t *store, size_t index, track_store_point_t *out_point);

/**
 * @brief  Number of live points in the store
 * @param  store: Store to inspect
 * @retval Live point count
 */
size_t track_store_count(const track_store_t *store);

#ifdef __cplusplus
}
#endif
