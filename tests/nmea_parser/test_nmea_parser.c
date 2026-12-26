#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nmea_parser.h"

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

#define RMC_OK         "$GNRMC,092750.000,A,3954.0000,N,11624.0000,E,20.0,90.0,261226,,,A*7A"
#define GGA_OK         "$GNGGA,092750.000,3954.0000,N,11624.0000,E,1,08,0.9,50.0,M,0.0,M,,*44"
#define RMC_VOID       "$GNRMC,092751.000,V,3954.0000,N,11624.0000,E,0.0,0.0,261226,,,N*68"
#define GGA_NO_FIX     "$GNGGA,092751.000,3954.0000,N,11624.0000,E,0,00,0.9,50.0,M,0.0,M,,*4C"
#define RMC_SOUTH_WEST "$GNRMC,010203.500,A,3354.0000,S,15112.0000,W,5.0,45.0,010126,,,A*4D"
#define GGA_DGPS       "$GNGGA,010203.500,3354.0000,S,15112.0000,W,2,04,1.2,12.5,M,0.0,M,,*4D"

static size_t feed_text(nmea_parser_t *parser, const char *text)
{
    return nmea_parser_feed(parser, (const uint8_t *)text, strlen(text));
}

static bool test_rmc_fix(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(feed_text(&parser, RMC_OK "\r\n") == 1);

    const hal_gps_info_t *fix = nmea_parser_get_fix(&parser);
    CHECK(fix != NULL);
    CHECK(fix->is_valid == 1);
    CHECK_NEAR(fix->latitude, 39.9, 1e-9);
    CHECK_NEAR(fix->longitude, 116.4, 1e-9);
    CHECK_NEAR(fix->speed, 37.04, 1e-4);
    CHECK_NEAR(fix->course, 90.0, 1e-6);
    CHECK(parser.sentence_count == 1);
    CHECK(parser.update_count == 1);
    CHECK(parser.malformed_count == 0);
    CHECK(parser.checksum_error_count == 0);
    return true;
}

static bool test_gga_satellites_and_altitude(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(feed_text(&parser, GGA_OK "\r\n") == 1);

    const hal_gps_info_t *fix = nmea_parser_get_fix(&parser);
    CHECK(fix->is_valid == 1);
    CHECK(fix->satellites == 8);
    CHECK_NEAR(fix->altitude, 50.0, 1e-4);
    CHECK_NEAR(fix->latitude, 39.9, 1e-9);
    CHECK_NEAR(fix->longitude, 116.4, 1e-9);
    return true;
}

static bool test_southern_west_coordinates(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(feed_text(&parser, RMC_SOUTH_WEST "\r\n" GGA_DGPS "\r\n") == 2);

    const hal_gps_info_t *fix = nmea_parser_get_fix(&parser);
    CHECK(fix->is_valid == 1);
    CHECK_NEAR(fix->latitude, -(33.0 + 54.0 / 60.0), 1e-9);
    CHECK_NEAR(fix->longitude, -(151.0 + 12.0 / 60.0), 1e-9);
    CHECK_NEAR(fix->speed, 5.0 * 1.852, 1e-4);
    CHECK_NEAR(fix->course, 45.0, 1e-6);
    CHECK(fix->satellites == 4);
    CHECK_NEAR(fix->altitude, 12.5, 1e-4);
    return true;
}

static bool test_rmc_void_and_gga_no_fix(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(feed_text(&parser, RMC_OK "\r\n" GGA_OK "\r\n") == 2);
    CHECK(nmea_parser_get_fix(&parser)->is_valid == 1);

    CHECK(feed_text(&parser, GGA_NO_FIX "\r\n") == 1);
    CHECK(nmea_parser_get_fix(&parser)->is_valid == 0);
    CHECK(nmea_parser_get_fix(&parser)->satellites == 0);

    CHECK(feed_text(&parser, RMC_VOID "\r\n") == 1);
    CHECK(nmea_parser_get_fix(&parser)->is_valid == 0);
    CHECK_NEAR(nmea_parser_get_fix(&parser)->speed, 0.0, 1e-9);
    return true;
}

static bool test_fragmented_input(void)
{
    static const char text[] = RMC_OK "\r\n" GGA_OK "\r\n";
    nmea_parser_t parser;
    nmea_parser_init(&parser);

    size_t updates = 0;
    for (size_t i = 0; i < sizeof(text) - 1; i++) {
        updates += nmea_parser_feed(&parser, (const uint8_t *)&text[i], 1);
    }
    CHECK(updates == 2);
    CHECK(parser.sentence_count == 2);
    CHECK(nmea_parser_get_fix(&parser)->satellites == 8);
    CHECK_NEAR(nmea_parser_get_fix(&parser)->altitude, 50.0, 1e-4);
    return true;
}

static bool test_noise_and_chunk_boundaries(void)
{
    static const char text[] = "garbage\r\n" GGA_OK "\r\n"
                               "still ignored\r\n" RMC_OK "\r\n";
    nmea_parser_t parser;
    nmea_parser_init(&parser);

    const size_t first = 17;
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)text, first) == 0);
    const size_t remaining = sizeof(text) - 1 - first;
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)text + first, remaining) == 2);
    CHECK(parser.sentence_count == 2);
    CHECK(parser.ignored_count == 0);
    CHECK(parser.malformed_count == 0);
    return true;
}

static bool test_bad_checksum(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(feed_text(&parser, RMC_OK "\r\n") == 1);
    const double previous_longitude = nmea_parser_get_fix(&parser)->longitude;

    static const char bad[] =
        "$GNRMC,092750.000,A,3954.0000,N,11625.0000,E,20.0,90.0,261226,,,A*00\r\n";
    CHECK(feed_text(&parser, bad) == 0);
    CHECK(parser.checksum_error_count == 1);
    CHECK(nmea_parser_get_fix(&parser)->longitude == previous_longitude);
    return true;
}

static bool test_other_sentences_ignored(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    static const char vtg[] = "$GPVTG,054.7,T,034.4,M,005.5,N,010.2,K*48\r\n";
    CHECK(feed_text(&parser, vtg) == 0);
    CHECK(parser.ignored_count == 1);
    CHECK(parser.update_count == 0);
    CHECK(nmea_parser_get_fix(&parser)->is_valid == 0);
    return true;
}

static bool test_malformed_sentences(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);

    static const char missing_checksum[] =
        "$GNRMC,092750.000,A,3954.0000,N,11624.0000,E,20.0,90.0,261226,,,A\r\n";
    static const char bad_minutes[] =
        "$GNGGA,092750.000,3960.0000,N,11624.0000,E,1,08,0.9,50.0,M,0.0,M,,*43\r\n";
    static const char bad_satellites[] =
        "$GNGGA,092750.000,3954.0000,N,11624.0000,E,1,AA,0.9,50.0,M,0.0,M,,*4C\r\n";
    static const char bad_hemisphere[] =
        "$GNRMC,092750.000,A,3954.0000,X,11624.0000,E,20.0,90.0,261226,,,A*6C\r\n";
    static const char bad_course[] =
        "$GNRMC,092750.000,A,3954.0000,N,11624.0000,E,20.0,361.0,261226,,,A*47\r\n";
    static const char short_rmc[] = "$GNRMC,092750.000,A*03\r\n";

    CHECK(feed_text(&parser, missing_checksum) == 0);
    CHECK(feed_text(&parser, bad_minutes) == 0);
    CHECK(feed_text(&parser, bad_satellites) == 0);
    CHECK(feed_text(&parser, bad_hemisphere) == 0);
    CHECK(feed_text(&parser, bad_course) == 0);
    CHECK(feed_text(&parser, short_rmc) == 0);

    CHECK(parser.malformed_count == 6);
    CHECK(parser.update_count == 0);
    CHECK(nmea_parser_get_fix(&parser)->is_valid == 0);
    return true;
}

static bool test_long_line_is_discarded(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);

    char line[200];
    memset(line, 'A', sizeof(line));
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)"$", 1) == 0);
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)line, sizeof(line)) == 0);
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)"\r\n", 2) == 0);
    CHECK(parser.malformed_count == 1);
    CHECK(parser.sentence_count == 0);

    CHECK(feed_text(&parser, RMC_OK "\r\n") == 1);
    CHECK(parser.sentence_count == 1);
    return true;
}

static bool test_null_and_empty(void)
{
    nmea_parser_t parser;
    nmea_parser_init(&parser);
    CHECK(nmea_parser_feed(&parser, NULL, 0) == 0);
    CHECK(nmea_parser_feed(&parser, (const uint8_t *)"", 0) == 0);
    CHECK(nmea_parser_get_fix(NULL) == NULL);
    nmea_parser_init(NULL);
    CHECK(nmea_parser_feed(NULL, (const uint8_t *)"x", 1) == 0);
    return true;
}

int main(void)
{
    struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"rmc_fix", test_rmc_fix},
        {"gga_satellites_and_altitude", test_gga_satellites_and_altitude},
        {"southern_west_coordinates", test_southern_west_coordinates},
        {"rmc_void_and_gga_no_fix", test_rmc_void_and_gga_no_fix},
        {"fragmented_input", test_fragmented_input},
        {"noise_and_chunk_boundaries", test_noise_and_chunk_boundaries},
        {"bad_checksum", test_bad_checksum},
        {"other_sentences_ignored", test_other_sentences_ignored},
        {"malformed_sentences", test_malformed_sentences},
        {"long_line_is_discarded", test_long_line_is_discarded},
        {"null_and_empty", test_null_and_empty},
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
