#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "track_simplifier.h"

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return false;                                                        \
        }                                                                        \
    } while (0)

#define CHECK_POINT(point, expected_x, expected_y)                                                 \
    do {                                                                                           \
        const double actual_x = (point).x;                                                         \
        const double actual_y = (point).y;                                                         \
        const double target_x = (expected_x);                                                      \
        const double target_y = (expected_y);                                                      \
        CHECK(actual_x == target_x || (actual_x > target_x - 1e-9 && actual_x < target_x + 1e-9)); \
        CHECK(actual_y == target_y || (actual_y > target_y - 1e-9 && actual_y < target_y + 1e-9)); \
    } while (0)

static bool test_single_point_and_flush(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 2.0);

    track_simplifier_push(&simplifier, 10.0, 20.0);
    CHECK(simplifier.count == 1);
    CHECK_POINT(points[0], 10.0, 20.0);
    CHECK(!simplifier.overflowed);

    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 1);

    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 1);
    return true;
}

static bool test_collinear_points_are_dropped(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 2.0);

    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 10.0, 0.0);
    track_simplifier_push(&simplifier, 20.0, 0.0);
    track_simplifier_push(&simplifier, 30.0, 0.0);
    CHECK(simplifier.count == 1);

    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 2);
    CHECK_POINT(points[0], 0.0, 0.0);
    CHECK_POINT(points[1], 30.0, 0.0);
    return true;
}

static bool test_corner_is_kept(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 2.0);

    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 10.0, 0.0);
    track_simplifier_push(&simplifier, 20.0, 0.0);
    track_simplifier_push(&simplifier, 30.0, 10.0);
    track_simplifier_push(&simplifier, 40.0, 20.0);
    track_simplifier_flush(&simplifier);

    CHECK(simplifier.count == 3);
    CHECK_POINT(points[0], 0.0, 0.0);
    CHECK_POINT(points[1], 20.0, 0.0);
    CHECK_POINT(points[2], 40.0, 20.0);
    return true;
}

static bool test_tolerance_boundary(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;

    track_simplifier_init(&simplifier, points, 8, 2.0);
    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 10.0, 0.0);
    track_simplifier_push(&simplifier, 20.0, 2.0);
    CHECK(simplifier.count == 1);
    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 2);
    CHECK_POINT(points[0], 0.0, 0.0);
    CHECK_POINT(points[1], 20.0, 2.0);

    track_simplifier_init(&simplifier, points, 8, 2.0);
    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 10.0, 0.0);
    track_simplifier_push(&simplifier, 20.0, 2.01);
    CHECK(simplifier.count == 2);
    CHECK_POINT(points[1], 10.0, 0.0);
    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 3);
    CHECK_POINT(points[2], 20.0, 2.01);
    return true;
}

static bool test_direction_reversal_keeps_turn(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 100.0);

    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 10.0, 0.0);
    track_simplifier_push(&simplifier, 9.0, 0.0);
    track_simplifier_flush(&simplifier);

    CHECK(simplifier.count == 3);
    CHECK_POINT(points[0], 0.0, 0.0);
    CHECK_POINT(points[1], 10.0, 0.0);
    CHECK_POINT(points[2], 9.0, 0.0);
    return true;
}

static bool test_curved_track_keeps_arc(void)
{
    /* A closed circle must remain a round loop, not collapse to a few points. */
    track_point_t points[128];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 128, 1.5);

    for (int degree = 0; degree < 360; degree += 2) {
        const double angle = (double)degree * 3.14159265358979323846 / 180.0;
        track_simplifier_push(&simplifier, 25.0 * cos(angle), 25.0 * sin(0.0 + angle));
    }
    track_simplifier_flush(&simplifier);

    CHECK(simplifier.count >= 12);

    /* Every emitted point stays on the circle and consecutive points stay close. */
    for (size_t i = 0; i < simplifier.count; i++) {
        const double radius = sqrt(points[i].x * points[i].x + points[i].y * points[i].y);
        CHECK(radius > 24.9 && radius < 25.1);
        if (i > 0) {
            const double chord =
                sqrt((points[i].x - points[i - 1].x) * (points[i].x - points[i - 1].x) +
                     (points[i].y - points[i - 1].y) * (points[i].y - points[i - 1].y));
            CHECK(chord < 10.0);
        }
    }
    return true;
}

static bool test_duplicate_points_are_ignored(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 2.0);

    track_simplifier_push(&simplifier, 1.0, 1.0);
    track_simplifier_push(&simplifier, 1.0, 1.0);
    track_simplifier_push(&simplifier, 1.0, 1.0);
    CHECK(simplifier.count == 1);

    track_simplifier_push(&simplifier, 20.0, 1.0);
    track_simplifier_push(&simplifier, 20.0, 1.0);
    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 2);
    CHECK_POINT(points[1], 20.0, 1.0);
    return true;
}

static bool test_zero_tolerance_emits_all_unique_points(void)
{
    track_point_t points[8];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 8, 0.0);

    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 1.0, 0.0);
    track_simplifier_push(&simplifier, 2.0, 0.0);
    track_simplifier_push(&simplifier, 2.0, 0.0);
    track_simplifier_flush(&simplifier);

    CHECK(simplifier.count == 3);
    CHECK_POINT(points[2], 2.0, 0.0);
    return true;
}

static bool test_buffer_capacity_and_overflow(void)
{
    track_point_t points[3];
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, points, 3, 0.0);

    track_simplifier_push(&simplifier, 0.0, 0.0);
    track_simplifier_push(&simplifier, 1.0, 0.0);
    track_simplifier_push(&simplifier, 2.0, 0.0);
    CHECK(simplifier.count == 3);
    CHECK(!simplifier.overflowed);

    track_simplifier_push(&simplifier, 3.0, 0.0);
    track_simplifier_push(&simplifier, 4.0, 0.0);
    CHECK(simplifier.count == 3);
    CHECK(simplifier.overflowed);
    CHECK_POINT(points[2], 2.0, 0.0);

    track_simplifier_flush(&simplifier);
    CHECK(simplifier.count == 3);
    return true;
}

static bool test_zero_capacity_and_null(void)
{
    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, NULL, 0, 2.0);
    track_simplifier_push(&simplifier, 1.0, 1.0);
    CHECK(simplifier.count == 0);
    CHECK(simplifier.overflowed);
    track_simplifier_flush(&simplifier);

    track_simplifier_init(NULL, NULL, 0, 2.0);
    track_simplifier_push(NULL, 1.0, 1.0);
    track_simplifier_flush(NULL);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"single_point_and_flush", test_single_point_and_flush},
        {"collinear_points_are_dropped", test_collinear_points_are_dropped},
        {"corner_is_kept", test_corner_is_kept},
        {"tolerance_boundary", test_tolerance_boundary},
        {"direction_reversal_keeps_turn", test_direction_reversal_keeps_turn},
        {"curved_track_keeps_arc", test_curved_track_keeps_arc},
        {"duplicate_points_are_ignored", test_duplicate_points_are_ignored},
        {"zero_tolerance_emits_all_unique_points", test_zero_tolerance_emits_all_unique_points},
        {"buffer_capacity_and_overflow", test_buffer_capacity_and_overflow},
        {"zero_capacity_and_null", test_zero_capacity_and_null},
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
