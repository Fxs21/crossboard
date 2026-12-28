#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "map_coord.h"

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            return false;                                                        \
        }                                                                        \
    } while (0)

static bool near(double actual, double expected, double tolerance)
{
    double delta = actual - expected;
    if (delta < 0.0) {
        delta = -delta;
    }
    return delta <= tolerance;
}

static bool test_wgs84_to_gcj(void)
{
    double latitude  = 0.0;
    double longitude = 0.0;
    map_coord_wgs84_to_gcj(30.5928, 114.3055, &latitude, &longitude);
    CHECK(near(latitude, 30.590390564305725, 1e-9));
    CHECK(near(longitude, 114.31094488843175, 1e-9));
    return true;
}

static bool test_wuhan_pixel_wgs84(void)
{
    int32_t x = 0;
    int32_t y = 0;
    map_coord_to_pixel(30.5928, 114.3055, 16, true, &x, &y);
    CHECK(x == 13715630);
    CHECK(y == 6889867);
    CHECK(x / 256 == 53576);
    CHECK(y / 256 == 26913);
    return true;
}

static bool test_wuhan_pixel_gcj02(void)
{
    int32_t x = 0;
    int32_t y = 0;
    map_coord_to_pixel(30.5928, 114.3055, 16, false, &x, &y);
    CHECK(x == 13715884);
    CHECK(y == 6889997);
    CHECK(x / 256 == 53577);
    CHECK(y / 256 == 26914);
    return true;
}

static bool test_null_outputs_are_allowed(void)
{
    map_coord_wgs84_to_gcj(30.5928, 114.3055, NULL, NULL);
    map_coord_to_pixel(30.5928, 114.3055, 16, false, NULL, NULL);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"wgs84_to_gcj", test_wgs84_to_gcj},
        {"wuhan_pixel_wgs84", test_wuhan_pixel_wgs84},
        {"wuhan_pixel_gcj02", test_wuhan_pixel_gcj02},
        {"null_outputs", test_null_outputs_are_allowed},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        if (!tests[i].run()) {
            fprintf(stderr, "FAILED: %s\n", tests[i].name);
            return 1;
        }
    }

    printf("map_coord: all tests passed\n");
    return 0;
}
