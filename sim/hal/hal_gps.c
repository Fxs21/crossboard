/**
 * @file hal_gps.c
 * @brief HAL GPS -- simulated circular track, CSV or GPX replay
 *
 * Default: a 100 m radius circle in Wuhan at 25.1 km/h, one lap every 90 seconds.
 * The speed is derived from the circle radius and period so the demo stays
 * within the 20..30 km/h test range.
 * With SIM_GPS_FILE=<path> the samples come from a fixed recording:
 *   - .csv: elapsed_ms,latitude,longitude,speed,course,satellites,is_valid
 *   - otherwise GPX track points: <trkpt lat= lon=> with optional <ele> and
 *     <time>; speed and course are derived from the previous fix
 */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif

#include "hal_gps.h"

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hal_gps_sim.h"
#include "log.h"

#define TAG "hal_gps"

#define SIM_SAMPLES_MAX 4096
#define GPX_LINE_CHARS  512
#define GPX_TIME_CHARS  32
#define CENTER_LAT      30.5928
#define CENTER_LON      114.3055
/* 100 m radius, 90 s per lap -> 2*pi*100/90 m/s = 25.1 km/h (20..30 km/h test range). */
#define RADIUS_M       100.0
#define PERIOD_SEC     90
#define EARTH_RADIUS_M 6371009.0
#define PI             3.14159265358979323846

typedef struct {
    uint32_t elapsed_ms;
    double latitude;
    double longitude;
    float altitude;
    float speed;
    float course;
    int16_t satellites;
    uint8_t is_valid;
} sim_gps_sample_t;

static sim_gps_sample_t s_samples[SIM_SAMPLES_MAX];
static size_t s_sample_count;
static bool s_replay;
static bool s_time_initialized;
static bool s_time_override;
static uint32_t s_time_override_ms;
static uint64_t s_start_ms;
static int64_t s_gpx_base_time_ms;
static bool s_gpx_have_base_time;

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static uint32_t get_elapsed_ms(void)
{
    if (s_time_override) {
        return s_time_override_ms;
    }
    if (!s_time_initialized) {
        s_start_ms         = monotonic_ms();
        s_time_initialized = true;
    }
    return (uint32_t)(monotonic_ms() - s_start_ms);
}

static void trim_line_end(char *line)
{
    size_t length = strlen(line);
    while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
        line[--length] = '\0';
    }
}

static bool has_csv_extension(const char *path)
{
    const size_t length = strlen(path);
    return length >= 4 && strcmp(path + length - 4, ".csv") == 0;
}

static bool load_csv(const char *path, FILE *file)
{
    char line[256];
    unsigned int line_number = 0;
    unsigned int bad_lines   = 0;
    bool seen_data           = false;
    while (fgets(line, sizeof(line), file) != NULL) {
        line_number++;
        trim_line_end(line);
        while (line[0] == ' ' || line[0] == '\t') {
            memmove(line, line + 1, strlen(line));
        }
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        sim_gps_sample_t sample = {0};
        int satellites          = 0;
        int is_valid            = 0;
        int fields =
            sscanf(line, "%u,%lf,%lf,%f,%f,%d,%d", &sample.elapsed_ms, &sample.latitude,
                   &sample.longitude, &sample.speed, &sample.course, &satellites, &is_valid);
        if (fields != 7) {
            if (!seen_data) {
                // Header row such as "elapsed_ms,latitude,...".
                continue;
            }
            bad_lines++;
            LOG_W(TAG, "ignoring malformed GPS replay line %u", line_number);
            continue;
        }
        if (s_sample_count > 0 && sample.elapsed_ms < s_samples[s_sample_count - 1].elapsed_ms) {
            LOG_W(TAG, "GPS replay time goes backwards on line %u", line_number);
            continue;
        }
        if (s_sample_count >= SIM_SAMPLES_MAX) {
            LOG_W(TAG, "GPS replay truncated at %u samples", (unsigned)SIM_SAMPLES_MAX);
            break;
        }
        sample.satellites           = (int16_t)satellites;
        sample.is_valid             = (uint8_t)(is_valid != 0);
        s_samples[s_sample_count++] = sample;
        seen_data                   = true;
    }

    if (s_sample_count == 0) {
        LOG_E(TAG, "GPS replay file has no valid rows: %s", path);
        return false;
    }
    if (bad_lines > 0) {
        LOG_W(TAG, "GPS replay skipped %u malformed rows", bad_lines);
    }
    LOG_I(TAG, "GPS replay loaded %u samples from %s", (unsigned)s_sample_count, path);
    return true;
}

static double gpx_distance_m(double latitude_1, double longitude_1, double latitude_2,
                             double longitude_2)
{
    const double radians  = PI / 180.0;
    const double delta    = (longitude_1 - longitude_2) * radians;
    const double sin_dlon = sin(delta);
    const double cos_dlon = cos(delta);
    latitude_1 *= radians;
    latitude_2 *= radians;
    const double sin_lat1 = sin(latitude_1);
    const double cos_lat1 = cos(latitude_1);
    const double sin_lat2 = sin(latitude_2);
    const double cos_lat2 = cos(latitude_2);
    const double a        = cos_lat1 * sin_lat2 - sin_lat1 * cos_lat2 * cos_dlon;
    const double b        = cos_lat2 * sin_dlon;
    const double c        = sin_lat1 * sin_lat2 + cos_lat1 * cos_lat2 * cos_dlon;
    return atan2(sqrt(a * a + b * b), c) * EARTH_RADIUS_M;
}

static double gpx_course_deg(double latitude_1, double longitude_1, double latitude_2,
                             double longitude_2)
{
    const double radians = PI / 180.0;
    const double dlon    = (longitude_2 - longitude_1) * radians;
    const double lat1    = latitude_1 * radians;
    const double lat2    = latitude_2 * radians;
    double course =
        atan2(sin(dlon) * cos(lat2), cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dlon));
    course = course / radians;
    if (course < 0.0) {
        course += 360.0;
    }
    return fmod(course + 360.0, 360.0);
}

static bool parse_gpx_time(const char *text, int64_t *out_ms)
{
    unsigned int year   = 0;
    unsigned int month  = 0;
    unsigned int day    = 0;
    unsigned int hour   = 0;
    unsigned int minute = 0;
    unsigned int second = 0;
    int consumed        = 0;
    if (sscanf(text, "%u-%u-%uT%u:%u:%u%n", &year, &month, &day, &hour, &minute, &second,
               &consumed) != 6) {
        return false;
    }

    const char *tail = text + consumed;
    if (*tail == '.') {
        tail++;
        while (isdigit((unsigned char)*tail)) {
            tail++;
        }
    }
    if (*tail != 'Z' || tail[1] != '\0') {
        return false;
    }

    struct tm time_value;
    memset(&time_value, 0, sizeof(time_value));
    time_value.tm_year  = (int)year - 1900;
    time_value.tm_mon   = (int)month - 1;
    time_value.tm_mday  = (int)day;
    time_value.tm_hour  = (int)hour;
    time_value.tm_min   = (int)minute;
    time_value.tm_sec   = (int)second;
    time_value.tm_isdst = 0;
    *out_ms             = (int64_t)timegm(&time_value) * 1000;
    return true;
}

static const char *find_attribute(const char *line, const char *name, char quote)
{
    const char *match = strstr(line, name);
    if (match == NULL) {
        return NULL;
    }
    match = strchr(match + strlen(name), quote);
    if (match == NULL) {
        return NULL;
    }
    return match + 1;
}

static bool parse_gpx_point(const char *line, double *latitude, double *longitude)
{
    const char *latitude_text  = find_attribute(line, "lat=", '"');
    const char *longitude_text = find_attribute(line, "lon=", '"');
    if (latitude_text == NULL || longitude_text == NULL) {
        return false;
    }
    char *lat_end = NULL;
    char *lon_end = NULL;
    const double lat = strtod(latitude_text, &lat_end);
    const double lon = strtod(longitude_text, &lon_end);
    if (lat_end == latitude_text || *lat_end != '"' || lon_end == longitude_text ||
        *lon_end != '"') {
        return false;
    }
    *latitude  = lat;
    *longitude = lon;
    return true;
}

static void gpx_commit_point(bool have_time, int64_t time_ms, uint32_t point_index,
                             int16_t satellites)
{
    sim_gps_sample_t *sample = &s_samples[point_index];
    if (have_time) {
        sample->elapsed_ms = (uint32_t)(time_ms - s_gpx_base_time_ms);
    } else {
        sample->elapsed_ms = point_index * 1000u;
    }
    sample->satellites = satellites;
    sample->is_valid   = 1;

    if (point_index > 0) {
        const sim_gps_sample_t *previous = &s_samples[point_index - 1];
        const double delta_seconds =
            ((double)sample->elapsed_ms - (double)previous->elapsed_ms) / 1000.0;
        if (delta_seconds > 0.0) {
            sample->speed  = (float)(gpx_distance_m(previous->latitude, previous->longitude,
                                                    sample->latitude, sample->longitude) /
                                    delta_seconds * 3.6);
            sample->course = (float)gpx_course_deg(previous->latitude, previous->longitude,
                                                   sample->latitude, sample->longitude);
        } else {
            sample->speed  = previous->speed;
            sample->course = previous->course;
        }
    }
}

static void load_gpx(const char *path, FILE *file)
{
    char line[GPX_LINE_CHARS];
    bool in_point         = false;
    bool have_time        = false;
    int64_t point_time_ms = 0;
    int16_t satellites    = 8;

    const char *satellite_text = getenv("SIM_GPS_SATELLITES");
    if (satellite_text != NULL) {
        satellites = (int16_t)atoi(satellite_text);
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        trim_line_end(line);

        const char *point_start = strstr(line, "<trkpt");
        if (point_start == NULL) {
            point_start = strstr(line, "<rtept");
        }
        if (point_start == NULL) {
            point_start = strstr(line, "<wpt");
        }
        if (point_start != NULL) {
            if (in_point && s_sample_count > 0) {
                gpx_commit_point(have_time, point_time_ms, (uint32_t)(s_sample_count - 1),
                                 satellites);
                in_point = false;
            }

            double latitude  = 0.0;
            double longitude = 0.0;
            if (parse_gpx_point(line, &latitude, &longitude)) {
                if (s_sample_count < SIM_SAMPLES_MAX) {
                    sim_gps_sample_t *sample = &s_samples[s_sample_count];
                    memset(sample, 0, sizeof(*sample));
                    sample->latitude  = latitude;
                    sample->longitude = longitude;
                    s_sample_count++;
                    in_point      = true;
                    have_time     = false;
                    point_time_ms = 0;
                } else {
                    LOG_W(TAG, "GPX replay truncated at %u samples", (unsigned)SIM_SAMPLES_MAX);
                    break;
                }
            }
            if (!in_point) {
                continue;
            }
        }

        if (!in_point) {
            continue;
        }

        const char *ele_start = strstr(line, "<ele>");
        if (ele_start != NULL) {
            s_samples[s_sample_count - 1].altitude = (float)strtod(ele_start + 5, NULL);
        }

        const char *time_start = strstr(line, "<time>");
        if (time_start != NULL) {
            const char *time_end = strstr(time_start + 6, "</time>");
            if (time_end != NULL) {
                char time_text[GPX_TIME_CHARS];
                const size_t length = (size_t)(time_end - (time_start + 6));
                if (length < sizeof(time_text)) {
                    memcpy(time_text, time_start + 6, length);
                    time_text[length] = '\0';
                    int64_t time_ms   = 0;
                    if (parse_gpx_time(time_text, &time_ms)) {
                        if (!s_gpx_have_base_time) {
                            s_gpx_base_time_ms   = time_ms;
                            s_gpx_have_base_time = true;
                        }
                        point_time_ms = time_ms;
                        have_time     = true;
                    } else {
                        LOG_W(TAG, "ignoring unsupported GPX time: %s", time_text);
                    }
                }
            }
        }

        if (strstr(line, "</trkpt") != NULL || strstr(line, "</rtept") != NULL ||
            strstr(line, "</wpt") != NULL) {
            gpx_commit_point(have_time, point_time_ms, (uint32_t)(s_sample_count - 1), satellites);
            in_point = false;
        }
    }

    if (in_point && s_sample_count > 0) {
        gpx_commit_point(have_time, point_time_ms, (uint32_t)(s_sample_count - 1), satellites);
    }

    if (s_sample_count == 0) {
        LOG_E(TAG, "GPX replay file has no track points: %s", path);
        return;
    }
    LOG_I(TAG, "GPX replay loaded %u points from %s", (unsigned)s_sample_count, path);
}

void hal_gps_init(void)
{
    memset(s_samples, 0, sizeof(s_samples));
    s_sample_count       = 0;
    s_replay             = false;
    s_time_initialized   = false;
    s_time_override      = false;
    s_time_override_ms   = 0;
    s_start_ms           = 0;
    s_gpx_base_time_ms   = 0;
    s_gpx_have_base_time = false;

    const char *path = getenv("SIM_GPS_FILE");
    if (path != NULL && path[0] != '\0') {
        FILE *file = fopen(path, "r");
        if (file == NULL) {
            LOG_E(TAG, "cannot open GPS replay file: %s", path);
        } else {
            if (has_csv_extension(path)) {
                s_replay = load_csv(path, file);
            } else {
                load_gpx(path, file);
                s_replay = s_sample_count > 0;
            }
            fclose(file);
        }
    }

    s_start_ms         = monotonic_ms();
    s_time_initialized = true;
}

void sim_gps_set_elapsed_ms(uint32_t elapsed_ms)
{
    s_time_override    = true;
    s_time_override_ms = elapsed_ms;
}

static size_t find_sample(uint32_t elapsed_ms)
{
    size_t low  = 0;
    size_t high = s_sample_count;
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        if (s_samples[mid].elapsed_ms <= elapsed_ms) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low == 0 ? 0 : low - 1;
}

static void fill_replay(uint32_t elapsed_ms, hal_gps_info_t *out_info)
{
    /* Replay intentionally holds the last sample after the recording ends;
     * callers keep the 1 Hz integration running for a fixed replay duration. */
    const sim_gps_sample_t *sample = &s_samples[find_sample(elapsed_ms)];
    out_info->latitude             = sample->latitude;
    out_info->longitude            = sample->longitude;
    out_info->altitude             = sample->altitude;
    out_info->speed                = sample->speed;
    out_info->course               = sample->course;
    out_info->satellites           = sample->satellites;
    out_info->is_valid             = sample->is_valid;
}

static void fill_demo(uint32_t elapsed_ms, hal_gps_info_t *out_info)
{
    const double seconds                    = (double)(elapsed_ms % (PERIOD_SEC * 1000u)) / 1000.0;
    const double angle                      = seconds / (double)PERIOD_SEC * 2.0 * PI;
    const double dx                         = cos(angle) * RADIUS_M;
    const double dy                         = sin(angle) * RADIUS_M;
    const double meters_per_degree_latitude = 111320.0;
    const double meters_per_degree_longitude =
        meters_per_degree_latitude * cos(CENTER_LAT * PI / 180.0);

    out_info->latitude  = CENTER_LAT + dy / meters_per_degree_latitude;
    out_info->longitude = CENTER_LON + dx / meters_per_degree_longitude;
    out_info->altitude  = 50.0f;
    out_info->speed     = (float)(2.0 * PI * RADIUS_M / (double)PERIOD_SEC * 3.6);
    // Position moves counter-clockwise in the east/north plane, so the
    // geographic course decreases with the polar angle.
    out_info->course     = (float)fmod(360.0 - angle * 180.0 / PI, 360.0);
    out_info->satellites = 8;
    out_info->is_valid   = 1;
}

void hal_gps_get_info(hal_gps_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    const uint32_t elapsed_ms = get_elapsed_ms();
    if (s_replay) {
        fill_replay(elapsed_ms, out_info);
    } else {
        fill_demo(elapsed_ms, out_info);
    }
}
