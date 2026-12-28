#include "track_store.h"

#include <stdlib.h>
#include <string.h>

static bool track_store_grow(track_store_t *store)
{
    if (store->capacity >= store->max_points) {
        return false;
    }

    size_t new_capacity =
        store->capacity == 0 ? TRACK_STORE_INITIAL_CAPACITY : store->capacity * 2u;
    if (new_capacity > store->max_points) {
        new_capacity = store->max_points;
    }
    if (new_capacity <= store->capacity) {
        return false;
    }

    track_store_point_t *new_points = malloc(new_capacity * sizeof(*new_points));
    if (new_points == NULL) {
        return false;
    }

    for (size_t i = 0; i < store->count; i++) {
        new_points[i] = store->points[(store->head + i) % store->capacity];
    }
    free(store->points);
    store->points   = new_points;
    store->capacity = new_capacity;
    store->head     = 0;
    return true;
}

void track_store_init(track_store_t *store, size_t max_bytes)
{
    if (store == NULL) {
        return;
    }
    memset(store, 0, sizeof(*store));
    store->max_points = max_bytes / sizeof(track_store_point_t);
}

void track_store_deinit(track_store_t *store)
{
    if (store == NULL) {
        return;
    }
    free(store->points);
    memset(store, 0, sizeof(*store));
}

void track_store_reset(track_store_t *store)
{
    if (store == NULL) {
        return;
    }
    store->head     = 0;
    store->count    = 0;
    store->has_last = false;
    store->version++;
}

void track_store_push(track_store_t *store, int32_t x, int32_t y)
{
    if (store == NULL || store->max_points == 0) {
        return;
    }

    if (store->has_last) {
        const int64_t dx = (int64_t)x - store->last_x;
        const int64_t dy = (int64_t)y - store->last_y;
        if (dx * dx + dy * dy <
            (int64_t)TRACK_STORE_SAMPLE_DISTANCE_PX * TRACK_STORE_SAMPLE_DISTANCE_PX) {
            return;
        }
    }

    if (store->count == store->capacity && store->capacity < store->max_points) {
        if (!track_store_grow(store)) {
            return;
        }
    }

    size_t slot;
    if (store->count < store->capacity) {
        slot = (store->head + store->count) % store->capacity;
        store->count++;
    } else {
        store->head = (store->head + 1u) % store->capacity;
        slot        = (store->head + store->count - 1u) % store->capacity;
    }
    store->points[slot].x = x;
    store->points[slot].y = y;
    store->last_x         = x;
    store->last_y         = y;
    store->has_last       = true;
    store->version++;
}

bool track_store_at(const track_store_t *store, size_t index, track_store_point_t *out_point)
{
    if (store == NULL || out_point == NULL || index >= store->count || store->points == NULL) {
        return false;
    }
    *out_point = store->points[(store->head + index) % store->capacity];
    return true;
}

size_t track_store_count(const track_store_t *store)
{
    return store == NULL ? 0 : store->count;
}
