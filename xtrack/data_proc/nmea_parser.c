#include "nmea_parser.h"

#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NMEA_FIELDS_MAX 20
#define KNOTS_TO_KPH    1.852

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

static bool parse_coordinate(const char *text, char hemisphere, double max_degrees,
                             double *out_value)
{
    if (text == NULL || text[0] == '\0') {
        return false;
    }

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
    if (text[0] == '.') {
        return false;
    }

    const double raw_value = strtod(text, NULL);
    const int degrees      = (int)(raw_value / 100.0);
    const double minutes   = raw_value - (double)degrees * 100.0;
    if (degrees < 0 || minutes < 0.0 || minutes >= 60.0) {
        return false;
    }

    double value = (double)degrees + minutes / 60.0;
    if (value > max_degrees) {
        return false;
    }
    if (hemisphere == 'S' || hemisphere == 'W') {
        value = -value;
    } else if (hemisphere != 'N' && hemisphere != 'E') {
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
    if (!parse_coordinate(fields[3], fields[4][0], 90.0, &latitude) ||
        !parse_coordinate(fields[5], fields[6][0], 180.0, &longitude) ||
        !parse_optional_number(fields[7], &speed_kn) ||
        !parse_optional_number(fields[8], &course)) {
        return NMEA_LINE_MALFORMED;
    }
    if (speed_kn < 0.0 || course < 0.0 || course > 360.0) {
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
    if (!parse_coordinate(fields[2], fields[3][0], 90.0, &latitude) ||
        !parse_coordinate(fields[4], fields[5][0], 180.0, &longitude) ||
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

static nmea_line_result_t process_line(nmea_parser_t *parser, char *line)
{
    char *checksum_mark = strchr(line, '*');
    if (checksum_mark == NULL || checksum_mark[1] == '\0' || checksum_mark[2] == '\0' ||
        checksum_mark[3] != '\0') {
        return NMEA_LINE_MALFORMED;
    }

    const int high = hex_value(checksum_mark[1]);
    const int low  = hex_value(checksum_mark[2]);
    if (high < 0 || low < 0) {
        return NMEA_LINE_MALFORMED;
    }

    uint8_t parity = 0;
    for (char *cursor = line; cursor < checksum_mark; cursor++) {
        parity ^= (uint8_t)*cursor;
    }
    if (parity != (uint8_t)((high << 4) | low)) {
        return NMEA_LINE_CHECKSUM_ERROR;
    }
    *checksum_mark = '\0';

    char *fields[NMEA_FIELDS_MAX];
    size_t field_count    = 0;
    fields[field_count++] = line;
    for (char *cursor = line; *cursor != '\0'; cursor++) {
        if (*cursor == ',') {
            *cursor = '\0';
            if (field_count >= NMEA_FIELDS_MAX) {
                return NMEA_LINE_MALFORMED;
            }
            fields[field_count++] = cursor + 1;
        }
    }

    const char *address = fields[0];
    if (strlen(address) != 5 || !isalpha((unsigned char)address[0]) ||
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

size_t nmea_parser_feed(nmea_parser_t *parser, const uint8_t *data, size_t length)
{
    if (parser == NULL || (data == NULL && length > 0)) {
        return 0;
    }

    size_t updates = 0;
    for (size_t i = 0; i < length; i++) {
        const uint8_t character = data[i];
        if (character == '$') {
            parser->priv.in_sentence = 1;
            parser->priv.discarding  = 0;
            parser->priv.line_length = 0;
            continue;
        }
        if (!parser->priv.in_sentence) {
            continue;
        }
        if (character == '\r') {
            continue;
        }
        if (character == '\n') {
            if (parser->priv.discarding != 0) {
                parser->priv.discarding = 0;
            } else {
                parser->sentence_count++;
                parser->priv.line[parser->priv.line_length] = '\0';
                const nmea_line_result_t result = process_line(parser, parser->priv.line);
                if (result == NMEA_LINE_UPDATED) {
                    parser->update_count++;
                    updates++;
                } else if (result == NMEA_LINE_CHECKSUM_ERROR) {
                    parser->checksum_error_count++;
                } else if (result == NMEA_LINE_MALFORMED) {
                    parser->malformed_count++;
                } else {
                    parser->ignored_count++;
                }
            }
            parser->priv.in_sentence = 0;
            parser->priv.line_length = 0;
            continue;
        }
        if (parser->priv.discarding != 0) {
            continue;
        }
        if (parser->priv.line_length >= sizeof(parser->priv.line) - 1) {
            parser->priv.discarding  = 1;
            parser->priv.line_length = 0;
            parser->malformed_count++;
            continue;
        }
        parser->priv.line[parser->priv.line_length++] = (char)character;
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
