#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gps_filter.h"

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return false;                                                        \
        }                                                                        \
    } while (0)

static hal_gps_info_t make_gps(uint8_t is_valid, int16_t satellites, double latitude,
                               double longitude, float speed)
{
    hal_gps_info_t gps;
    memset(&gps, 0, sizeof(gps));
    gps.is_valid   = is_valid;
    gps.satellites = satellites;
    gps.latitude   = latitude;
    gps.longitude  = longitude;
    gps.speed      = speed;
    return gps;
}

static bool test_classify_thresholds(void)
{
    hal_gps_info_t gps = make_gps(1, 0, 0.0, 0.0, 0.0f);
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_NO_FIX);

    gps.satellites = 2;
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_NO_FIX);

    gps.satellites = 3;
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_UNSTABLE);

    gps.satellites = 7;
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_UNSTABLE);

    gps.satellites = 8;
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_FIXED);

    gps.satellites = 12;
    CHECK(gps_filter_classify(&gps) == GPS_FILTER_STATUS_FIXED);
    return true;
}

static bool test_invalid_fix_is_not_usable(void)
{
    gps_filter_t filter;
    gps_filter_init(&filter);
    CHECK(!gps_filter_is_usable(&filter));

    hal_gps_info_t gps = make_gps(0, 10, 39.9, 116.4, 20.0f);
    CHECK(gps_filter_update(&filter, &gps) == GPS_FILTER_STATUS_NO_FIX);
    CHECK(!gps_filter_is_usable(&filter));

    const hal_gps_info_t *stored = gps_filter_get_fix(&filter);
    CHECK(stored != NULL);
    CHECK(stored->is_valid == 0);
    CHECK(stored->satellites == 10);
    CHECK(stored->speed == 20.0f);
    return true;
}

static bool test_usable_values(void)
{
    gps_filter_t filter;
    gps_filter_init(&filter);

    hal_gps_info_t gps = make_gps(1, 3, 39.9, 116.4, 5.0f);
    CHECK(gps_filter_update(&filter, &gps) == GPS_FILTER_STATUS_UNSTABLE);
    CHECK(gps_filter_is_usable(&filter));

    gps.satellites = 8;
    CHECK(gps_filter_update(&filter, &gps) == GPS_FILTER_STATUS_FIXED);
    CHECK(gps_filter_is_usable(&filter));

    gps.is_valid = 0;
    CHECK(gps_filter_update(&filter, &gps) == GPS_FILTER_STATUS_NO_FIX);
    CHECK(!gps_filter_is_usable(&filter));
    return true;
}

static bool test_zero_satellites_with_valid_flag(void)
{
    gps_filter_t filter;
    gps_filter_init(&filter);
    hal_gps_info_t gps = make_gps(1, 0, 39.9, 116.4, 5.0f);
    CHECK(gps_filter_update(&filter, &gps) == GPS_FILTER_STATUS_NO_FIX);
    CHECK(!gps_filter_is_usable(&filter));
    return true;
}

static bool test_null_handling(void)
{
    gps_filter_t filter;
    gps_filter_init(&filter);
    CHECK(gps_filter_classify(NULL) == GPS_FILTER_STATUS_NO_FIX);
    CHECK(gps_filter_update(NULL, NULL) == GPS_FILTER_STATUS_NO_FIX);
    CHECK(gps_filter_get_fix(NULL) == NULL);
    CHECK(!gps_filter_is_usable(NULL));
    gps_filter_init(NULL);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"classify_thresholds", test_classify_thresholds},
        {"invalid_fix_is_not_usable", test_invalid_fix_is_not_usable},
        {"usable_values", test_usable_values},
        {"zero_satellites_with_valid_flag", test_zero_satellites_with_valid_flag},
        {"null_handling", test_null_handling},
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
