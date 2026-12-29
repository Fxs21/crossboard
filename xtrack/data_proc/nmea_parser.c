#include "nmea_parser.h"

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define NMEA_FIELDS_MAX      20
#define KNOTS_TO_KPH         1.852
#define NMEA_CHECKSUM_CHARS  2
#define NMEA_ADDRESS_LEN     5
#define NMEA_MIN_SPEED       0.0
#define NMEA_MAX_COURSE      360.0
#define NMEA_MAX_LAT_DEGREES 90.0
#define NMEA_MAX_LON_DEGREES 180.0
#define NMEA_MINUTES_PER_DEG 60.0
#define NMEA_DEGREE_SCALE    100.0

typedef enum {
    NMEA_LINE_MALFORMED,
    NMEA_LINE_CHECKSUM_ERROR,
    NMEA_LINE_IGNORED,
    NMEA_LINE_UPDATED,
} nmea_line_result_t;

static int hex_value(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    return -1;
}

static bool parse_number(const char *text, double *out_value)
{
    if (text == NULL || text[0] == '\0') {
        return false;
    }

    char *end          = NULL;
    const double value = strtod(text, &end);
    if (end == text || *end != '\0' || !isfinite(value)) {
        return false;
    }
    *out_value = value;
    return true;
}

static bool parse_optional_number(const char *text, double *out_value)
{
    if (text == NULL || text[0] == '\0') {
        *out_value = 0.0;
        return true;
    }
    return parse_number(text, out_value);
}

static bool parse_integer(const char *text, int *out_value)
{
    if (text == NULL || text[0] == '\0') {
        return false;
    }

    char *end        = NULL;
    const long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < INT_MIN || value > INT_MAX) {
        return false;
    }
    *out_value = (int)value;
    return true;
}

/* NMEA coordinates are ddmm.mmmm or dddmm.mmmm; reject anything but digits
 * and a single decimal point before converting. */
static bool coordinate_digits_valid(const char *text)
{
    bool decimal_seen = false;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '.') {
            if (decimal_seen) {
                return false;
            }
            decimal_seen = true;
        } else if (!isdigit((unsigned char)*cursor)) {
            return false;
        }
    }
    return text[0] != '.';
}

static bool coordinate_fix_hemisphere(double *value, char hemisphere, double max_degrees)
{
    if (*value > max_degrees) {
        return false;
    }
    if (hemisphere == 'S' || hemisphere == 'W') {
        *value = -*value;
    } else if (hemisphere != 'N' && hemisphere != 'E') {
        return false;
    }
    return true;
}

static bool parse_coordinate(const char *text, char hemisphere, double max_degrees,
                             double *out_value)
{
    if (text == NULL || text[0] == '\0' || !coordinate_digits_valid(text)) {
        return false;
    }

    const double raw_value = strtod(text, NULL);
    const int degrees      = (int)(raw_value / NMEA_DEGREE_SCALE);
    const double minutes   = raw_value - (double)degrees * NMEA_DEGREE_SCALE;
    if (degrees < 0 || minutes < 0.0 || minutes >= NMEA_MINUTES_PER_DEG) {
        return false;
    }

    double value = (double)degrees + minutes / NMEA_MINUTES_PER_DEG;
    if (!coordinate_fix_hemisphere(&value, hemisphere, max_degrees)) {
        return false;
    }
    *out_value = value;
    return true;
}

static nmea_line_result_t process_rmc(nmea_parser_t *parser, char **fields, size_t field_count)
{
    if (field_count < 10) {
        return NMEA_LINE_MALFORMED;
    }

    if (fields[2][0] != 'A') {
        parser->fix.is_valid = 0;
        parser->fix.speed    = 0.0f;
        parser->fix.course   = 0.0f;
        return NMEA_LINE_UPDATED;
    }

    double latitude  = 0.0;
    double longitude = 0.0;
    double speed_kn  = 0.0;
    double course    = 0.0;
    if (!parse_coordinate(fields[3], fields[4][0], NMEA_MAX_LAT_DEGREES, &latitude) ||
        !parse_coordinate(fields[5], fields[6][0], NMEA_MAX_LON_DEGREES, &longitude) ||
        !parse_optional_number(fields[7], &speed_kn) ||
        !parse_optional_number(fields[8], &course)) {
        return NMEA_LINE_MALFORMED;
    }
    if (speed_kn < NMEA_MIN_SPEED || course < 0.0 || course > NMEA_MAX_COURSE) {
        return NMEA_LINE_MALFORMED;
    }

    parser->fix.latitude  = latitude;
    parser->fix.longitude = longitude;
    parser->fix.speed     = (float)(speed_kn * KNOTS_TO_KPH);
    parser->fix.course    = (float)course;
    parser->fix.is_valid  = 1;
    return NMEA_LINE_UPDATED;
}

static nmea_line_result_t process_gga(nmea_parser_t *parser, char **fields, size_t field_count)
{
    if (field_count < 10) {
        return NMEA_LINE_MALFORMED;
    }

    int quality    = 0;
    int satellites = 0;
    if (!parse_integer(fields[6], &quality) || !parse_integer(fields[7], &satellites) ||
        satellites < 0 || satellites > INT16_MAX) {
        return NMEA_LINE_MALFORMED;
    }

    if (quality == 0) {
        parser->fix.satellites = (int16_t)satellites;
        parser->fix.is_valid   = 0;
        return NMEA_LINE_UPDATED;
    }

    double latitude  = 0.0;
    double longitude = 0.0;
    double altitude  = 0.0;
    if (!parse_coordinate(fields[2], fields[3][0], NMEA_MAX_LAT_DEGREES, &latitude) ||
        !parse_coordinate(fields[4], fields[5][0], NMEA_MAX_LON_DEGREES, &longitude) ||
        !parse_optional_number(fields[9], &altitude)) {
        return NMEA_LINE_MALFORMED;
    }

    parser->fix.latitude   = latitude;
    parser->fix.longitude  = longitude;
    parser->fix.altitude   = (float)altitude;
    parser->fix.satellites = (int16_t)satellites;
    parser->fix.is_valid   = 1;
    return NMEA_LINE_UPDATED;
}

static bool checksum_parse(char *line, char **out_checksum, int *out_expected)
{
    char *checksum_mark = strchr(line, '*');
    if (checksum_mark == NULL || checksum_mark[1] == '\0' || checksum_mark[2] == '\0' ||
        checksum_mark[3] != '\0') {
        return false;
    }

    const int high = hex_value(checksum_mark[1]);
    const int low  = hex_value(checksum_mark[2]);
    if (high < 0 || low < 0) {
        return false;
    }

    *out_checksum = checksum_mark;
    *out_expected = (high << 4) | low;
    return true;
}

static uint8_t checksum_compute(const char *begin, const char *end)
{
    uint8_t parity = 0;
    for (const char *cursor = begin; cursor < end; cursor++) {
        parity ^= (uint8_t)*cursor;
    }
    return parity;
}

static size_t split_fields(char *line, char **fields, size_t max_fields)
{
    size_t field_count    = 0;
    fields[field_count++] = line;
    for (char *cursor = line; *cursor != '\0'; cursor++) {
        if (*cursor == ',') {
            *cursor = '\0';
            if (field_count >= max_fields) {
                return 0;
            }
            fields[field_count++] = cursor + 1;
        }
    }
    return field_count;
}

static nmea_line_result_t process_line(nmea_parser_t *parser, char *line)
{
    char *checksum_mark = NULL;
    int expected        = 0;
    if (!checksum_parse(line, &checksum_mark, &expected)) {
        return NMEA_LINE_MALFORMED;
    }
    if (checksum_compute(line, checksum_mark) != (uint8_t)expected) {
        return NMEA_LINE_CHECKSUM_ERROR;
    }
    *checksum_mark = '\0';

    char *fields[NMEA_FIELDS_MAX];
    const size_t field_count = split_fields(line, fields, NMEA_FIELDS_MAX);
    if (field_count == 0) {
        return NMEA_LINE_MALFORMED;
    }

    const char *address = fields[0];
    if (strlen(address) != NMEA_ADDRESS_LEN || !isalpha((unsigned char)address[0]) ||
        !isalpha((unsigned char)address[1])) {
        return NMEA_LINE_IGNORED;
    }

    if (strcmp(address + 2, "RMC") == 0) {
        return process_rmc(parser, fields, field_count);
    }
    if (strcmp(address + 2, "GGA") == 0) {
        return process_gga(parser, fields, field_count);
    }
    return NMEA_LINE_IGNORED;
}

void nmea_parser_init(nmea_parser_t *parser)
{
    if (parser == NULL) {
        return;
    }
    memset(parser, 0, sizeof(*parser));
}

static void counter_record(nmea_parser_t *parser, nmea_line_result_t result, size_t *updates)
{
    if (result == NMEA_LINE_UPDATED) {
        parser->update_count++;
        (*updates)++;
    } else if (result == NMEA_LINE_CHECKSUM_ERROR) {
        parser->checksum_error_count++;
    } else if (result == NMEA_LINE_MALFORMED) {
        parser->malformed_count++;
    } else {
        parser->ignored_count++;
    }
}

static void line_finish(nmea_parser_t *parser, size_t *updates)
{
    if (parser->priv.discarding != 0) {
        parser->priv.discarding = 0;
        return;
    }
    parser->sentence_count++;
    parser->priv.line[parser->priv.line_length] = '\0';
    const nmea_line_result_t result             = process_line(parser, parser->priv.line);
    counter_record(parser, result, updates);
}

static bool feed_character(nmea_parser_t *parser, uint8_t character, size_t *updates)
{
    if (character == '$') {
        parser->priv.in_sentence = 1;
        parser->priv.discarding  = 0;
        parser->priv.line_length = 0;
        return true;
    }
    if (!parser->priv.in_sentence) {
        return true;
    }
    if (character == '\r') {
        return true;
    }
    if (character == '\n') {
        line_finish(parser, updates);
        parser->priv.in_sentence = 0;
        parser->priv.line_length = 0;
        return true;
    }
    if (parser->priv.discarding != 0) {
        return true;
    }
    if (parser->priv.line_length >= sizeof(parser->priv.line) - 1) {
        parser->priv.discarding  = 1;
        parser->priv.line_length = 0;
        parser->malformed_count++;
        return true;
    }
    parser->priv.line[parser->priv.line_length++] = (char)character;
    return true;
}

size_t nmea_parser_feed(nmea_parser_t *parser, const uint8_t *data, size_t length)
{
    if (parser == NULL || (data == NULL && length > 0)) {
        return 0;
    }

    size_t updates = 0;
    for (size_t i = 0; i < length; i++) {
        (void)feed_character(parser, data[i], &updates);
    }
    return updates;
}

const hal_gps_info_t *nmea_parser_get_fix(const nmea_parser_t *parser)
{
    if (parser == NULL) {
        return NULL;
    }
    return &parser->fix;
}
