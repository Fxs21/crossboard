#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "track_store.h"

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return false;                                                        \
        }                                                                        \
    } while (0)

#define CHECK_POINT(store, index, expected_x, expected_y) \
    do {                                                  \
        track_store_point_t point;                        \
        CHECK(track_store_at((store), (index), &point));  \
        CHECK(point.x == (expected_x));                   \
        CHECK(point.y == (expected_y));                   \
    } while (0)

static bool test_grows_and_keeps_order(void)
{
    track_store_t store;
    track_store_init(&store, 32 * sizeof(track_store_point_t));
    CHECK(store.count == 0);
    CHECK(store.points == NULL);

    for (int i = 0; i < 20; i++) {
        track_store_push(&store, i * 10, 0);
    }
    CHECK(track_store_count(&store) == 20);
    CHECK(store.capacity >= 20);
    CHECK(store.version == 20);
    for (int i = 0; i < 20; i++) {
        CHECK_POINT(&store, (size_t)i, i * 10, 0);
    }

    track_store_deinit(&store);
    CHECK(store.points == NULL);
    CHECK(store.count == 0);
    return true;
}

static bool test_sampling_threshold(void)
{
    track_store_t store;
    track_store_init(&store, 16 * sizeof(track_store_point_t));

    track_store_push(&store, 0, 0);
    CHECK(store.count == 1);
    track_store_push(&store, 1, 1);
    CHECK(store.count == 1);
    track_store_push(&store, 2, 0);
    CHECK(store.count == 2);
    CHECK_POINT(&store, 1, 2, 0);

    track_store_deinit(&store);
    return true;
}

static bool test_budget_overwrites_oldest(void)
{
    track_store_t store;
    track_store_init(&store, 4 * sizeof(track_store_point_t));

    for (int i = 0; i < 6; i++) {
        track_store_push(&store, i * 10, i);
    }
    CHECK(store.capacity == 4);
    CHECK(store.count == 4);
    for (int i = 0; i < 4; i++) {
        CHECK_POINT(&store, (size_t)i, (i + 2) * 10, i + 2);
    }

    track_store_deinit(&store);
    return true;
}

static bool test_reset_clears_sampling_anchor(void)
{
    track_store_t store;
    track_store_init(&store, 8 * sizeof(track_store_point_t));

    track_store_push(&store, 10, 10);
    track_store_reset(&store);
    CHECK(store.count == 0);
    CHECK(store.points != NULL);
    CHECK(store.version == 2);

    track_store_push(&store, 10, 10);
    CHECK(store.count == 1);
    CHECK_POINT(&store, 0, 10, 10);

    track_store_deinit(&store);
    return true;
}

static bool test_invalid_arguments(void)
{
    track_store_t store;
    track_store_init(&store, 0);
    track_store_push(&store, 10, 10);
    CHECK(store.count == 0);
    CHECK(!track_store_at(&store, 0, &(track_store_point_t){0}));
    CHECK(track_store_count(NULL) == 0);
    CHECK(!track_store_at(NULL, 0, &(track_store_point_t){0}));
    track_store_init(NULL, 16);
    track_store_push(NULL, 1, 2);
    track_store_reset(NULL);
    track_store_deinit(NULL);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"grows_and_keeps_order", test_grows_and_keeps_order},
        {"sampling_threshold", test_sampling_threshold},
        {"budget_overwrites_oldest", test_budget_overwrites_oldest},
        {"reset_clears_sampling_anchor", test_reset_clears_sampling_anchor},
        {"invalid_arguments", test_invalid_arguments},
    };

    int failures = 0;
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        const bool passed = tests[i].run();
        printf("%s %s\n", passed ? "PASS" : "FAIL", tests[i].name);
        if (!passed) {
            failures++;
        }
    }
    printf("%zu tests, %d failed\n", sizeof(tests) / sizeof(tests[0]), failures);
    return failures == 0 ? 0 : 1;
}
