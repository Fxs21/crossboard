#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/hal_gps.h"
#include "sport_status_calc.h"
#include "time_format.h"

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return false;                                                        \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(actual, expected, tolerance)                                             \
    do {                                                                                    \
        const double actual_value   = (double)(actual);                                     \
        const double expected_value = (double)(expected);                                   \
        if (fabs(actual_value - expected_value) > (double)(tolerance)) {                    \
            fprintf(stderr, "FAIL %s:%d: %s = %.12g, expected %.12g +/- %.12g\n", __FILE__, \
                    __LINE__, #actual, actual_value, expected_value, (double)(tolerance));  \
            return false;                                                                   \
        }                                                                                   \
    } while (0)

#define LAT_STEP_DEG 0.00009
#define BASE_LAT     39.9
#define BASE_LON     116.4
// Produced by upstream X-Track TinyGPS++ 1.1.0 distanceBetween() with the
// upstream ArduinoAPI DEG_TO_RAD float constant.
#define STEP_DISTANCE_M 10.007557456628

static hal_gps_info_t make_gps(double latitude, double longitude, float speed, int16_t satellites)
{
    hal_gps_info_t gps;
    memset(&gps, 0, sizeof(gps));
    gps.latitude   = latitude;
    gps.longitude  = longitude;
    gps.speed      = speed;
    gps.satellites = satellites;
    gps.is_valid   = 1;
    gps.course     = 0.0f;
    gps.altitude   = 0.0f;
    return gps;
}

static bool test_distance_matches_upstream_tinygps(void)
{
    // Expected values were generated with X-Track TinyGPS++ 1.1.0
    // distanceBetween() (R = 6371009 m). The stored precision is 1e-6 m.
    CHECK_NEAR(sport_status_calc_distance_m(0.0, 0.0, 0.0, 0.0), 0.0, 1e-9);
    CHECK_NEAR(sport_status_calc_distance_m(0.0, 0.0, 0.0, 1.0), 111195.082862833486, 0.001);
    CHECK_NEAR(sport_status_calc_distance_m(BASE_LAT, BASE_LON, BASE_LAT + LAT_STEP_DEG, BASE_LON),
               STEP_DISTANCE_M, 0.001);
    CHECK_NEAR(sport_status_calc_distance_m(BASE_LAT, BASE_LON, 39.901, 116.401), 140.147001717884,
               0.01);

    // The spherical formula is symmetric, up to floating point rounding.
    const double forward = sport_status_calc_distance_m(BASE_LAT, BASE_LON, 39.901, 116.401);
    const double reverse = sport_status_calc_distance_m(39.901, 116.401, BASE_LAT, BASE_LON);
    CHECK_NEAR(forward, reverse, 1e-6);
    return true;
}

static bool test_steady_cumulative_update(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);

    for (int i = 0; i < 4; i++) {
        const hal_gps_info_t gps = make_gps(BASE_LAT + LAT_STEP_DEG * i, BASE_LON, 36.0f, 8);
        sport_status_calc_update(&calc, &gps, 1000);
    }

    const sport_status_t *status = &calc.status;
    CHECK_NEAR(status->speed_kph, 36.0, 1e-6);
    CHECK_NEAR(status->max_speed_kph, 36.0, 1e-6);
    // The first fix only establishes the reference position, matching
    // upstream SportStatus_GetDistanceOffset().
    CHECK_NEAR(status->single_distance_m, 3.0 * STEP_DISTANCE_M, 1e-4);
    CHECK_NEAR(status->total_distance_m, status->single_distance_m, 1e-6);
    CHECK(status->single_time_ms == 4000);
    CHECK(status->total_time_ms == 4000);
    CHECK_NEAR(status->avg_speed_kph, 3.0 * STEP_DISTANCE_M * 1000.0 / 4000.0 * 3.6, 1e-4);
    CHECK_NEAR(status->single_calorie, 1.3, 1e-6);
    return true;
}

static bool test_first_fix_and_repeated_fix(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);
    const hal_gps_info_t gps = make_gps(BASE_LAT, BASE_LON, 36.0f, 8);

    sport_status_calc_update(&calc, &gps, 500);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);
    CHECK(calc.status.single_time_ms == 500);
    CHECK(calc.status.single_calorie > 0.0);

    sport_status_calc_update(&calc, &gps, 500);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);
    CHECK(calc.status.single_time_ms == 1000);
    return true;
}

static bool test_stationary_and_invalid_speed(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);

    hal_gps_info_t gps = make_gps(BASE_LAT, BASE_LON, 36.0f, 2);
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK_NEAR(calc.status.speed_kph, 0.0, 1e-9);
    CHECK_NEAR(calc.status.single_time_ms, 0.0, 1e-9);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);

    gps = make_gps(BASE_LAT, BASE_LON, 1.0f, 8);
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK_NEAR(calc.status.speed_kph, 0.0, 1e-9);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);

    gps = make_gps(BASE_LAT, BASE_LON, 1.01f, 3);
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK_NEAR(calc.status.speed_kph, 1.01, 1e-6);
    CHECK(calc.status.single_time_ms == 1000);

    // Satellites >= 3 is the upstream speed gate; position validity does not
    // clear an already acceptable speed.
    gps          = make_gps(BASE_LAT, BASE_LON, 30.0f, 5);
    gps.is_valid = 0;
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK_NEAR(calc.status.speed_kph, 30.0, 1e-6);
    CHECK(calc.status.single_time_ms == 2000);
    return true;
}

static bool test_same_fix_every_500ms(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);

    // GPS publishes once a second while SportStatus runs twice a second.
    // Repeating the same fix must add time but never distance.
    hal_gps_info_t gps = make_gps(BASE_LAT, BASE_LON, 36.0f, 8);
    sport_status_calc_update(&calc, &gps, 500);
    sport_status_calc_update(&calc, &gps, 500);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);
    CHECK(calc.status.single_time_ms == 1000);

    gps = make_gps(BASE_LAT + LAT_STEP_DEG, BASE_LON, 36.0f, 8);
    sport_status_calc_update(&calc, &gps, 500);
    CHECK(calc.status.single_distance_m > STEP_DISTANCE_M - 1e-3);
    CHECK(calc.status.single_time_ms == 1500);

    sport_status_calc_update(&calc, &gps, 500);
    CHECK_NEAR(calc.status.single_distance_m, STEP_DISTANCE_M, 1e-3);
    CHECK(calc.status.single_time_ms == 2000);
    CHECK_NEAR(calc.status.avg_speed_kph, STEP_DISTANCE_M * 1000.0 / 2000.0 * 3.6, 1e-3);
    return true;
}

static bool test_signal_interruption(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);

    hal_gps_info_t gps = make_gps(BASE_LAT, BASE_LON, 36.0f, 8);
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK(calc.status.single_time_ms == 1000);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);

    gps = make_gps(BASE_LAT + LAT_STEP_DEG, BASE_LON, 36.0f, 0);
    sport_status_calc_update(&calc, &gps, 1000);
    CHECK_NEAR(calc.status.speed_kph, 0.0, 1e-9);
    CHECK(calc.status.single_time_ms == 2000);
    CHECK_NEAR(calc.status.single_distance_m, 0.0, 1e-9);
    CHECK_NEAR(calc.status.single_calorie, 0.325, 1e-6);
    return true;
}

static bool test_avg_and_max_tracking(void)
{
    sport_status_calc_t calc;
    sport_status_calc_init(&calc);

    hal_gps_info_t gps = make_gps(BASE_LAT, BASE_LON, 10.0f, 8);
    sport_status_calc_update(&calc, &gps, 1000);
    gps = make_gps(BASE_LAT + LAT_STEP_DEG, BASE_LON, 30.0f, 8);
    sport_status_calc_update(&calc, &gps, 1000);
    gps = make_gps(BASE_LAT + 2.0 * LAT_STEP_DEG, BASE_LON, 20.0f, 8);
    sport_status_calc_update(&calc, &gps, 1000);

    CHECK_NEAR(calc.status.max_speed_kph, 30.0, 1e-6);
    CHECK_NEAR(calc.status.avg_speed_kph, 2.0 * STEP_DISTANCE_M * 1000.0 / 3000.0 * 3.6, 1e-4);
    CHECK(calc.status.single_time_ms == 3000);
    return true;
}

static bool test_elapsed_wrap(void)
{
    CHECK(sport_status_calc_elapsed_ms(10u, UINT32_MAX - 9u) == 20u);
    CHECK(sport_status_calc_elapsed_ms(0u, 0u) == 0u);
    CHECK(sport_status_calc_elapsed_ms(1000u, 250u) == 750u);
    return true;
}

static bool test_time_format(void)
{
    char text[32] = {0};

    time_format_duration_ms(0u, text, sizeof(text));
    CHECK(strcmp(text, "0:00:00") == 0);

    time_format_duration_ms(999u, text, sizeof(text));
    CHECK(strcmp(text, "0:00:00") == 0);

    time_format_duration_ms(1000u, text, sizeof(text));
    CHECK(strcmp(text, "0:00:01") == 0);

    time_format_duration_ms(59999u, text, sizeof(text));
    CHECK(strcmp(text, "0:00:59") == 0);

    time_format_duration_ms(60000u, text, sizeof(text));
    CHECK(strcmp(text, "0:01:00") == 0);

    time_format_duration_ms(3661000u, text, sizeof(text));
    CHECK(strcmp(text, "1:01:01") == 0);

    time_format_duration_ms(2u * (uint64_t)UINT32_MAX, text, sizeof(text));
    CHECK(strcmp(text, "2386:05:34") == 0);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"distance_matches_upstream_tinygps", test_distance_matches_upstream_tinygps},
        {"steady_cumulative_update", test_steady_cumulative_update},
        {"first_fix_and_repeated_fix", test_first_fix_and_repeated_fix},
        {"stationary_and_invalid_speed", test_stationary_and_invalid_speed},
        {"same_fix_every_500ms", test_same_fix_every_500ms},
        {"signal_interruption", test_signal_interruption},
        {"avg_and_max_tracking", test_avg_and_max_tracking},
        {"elapsed_wrap", test_elapsed_wrap},
        {"time_format", test_time_format},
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
