// Test-only reference for the SportStatus calculation.
//
// distance_between() mirrors TinyGPS++ 1.1.0 distanceBetween() by Mikal Hart
// (LGPL-2.1), as used by X-Track. update() mirrors DP_SportStatus.cpp
// (MIT, _VIFEXTech) and the upstream ArduinoAPI DEG_TO_RAD float constant.
// Nothing in this file is linked into the firmware.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{

struct gps_info_t {
    double latitude;
    double longitude;
    float speed;
    int16_t satellites;
    bool is_valid;
};

struct status_t {
    float speed_kph         = 0.0f;
    float max_speed_kph     = 0.0f;
    float avg_speed_kph     = 0.0f;
    float single_distance_m = 0.0f;
    uint64_t single_time_ms = 0;
    float single_calorie    = 0.0f;
    float total_distance_m  = 0.0f;
    uint64_t total_time_ms  = 0;
    bool has_position       = false;
    double prev_latitude    = 0.0;
    double prev_longitude   = 0.0;
};

constexpr double EARTH_RADIUS_M = 6371009.0;
// Same float literal as X-Track ArduinoAPI/Arduino.h DEG_TO_RAD.
constexpr double DEG_TO_RAD         = 0.017453292519943295769236907684886f;
constexpr float WEIGHT_KG           = 65.0f;
constexpr float CALORIE_COEFFICIENT = 0.5f;

double distance_between(double latitude_1, double longitude_1, double latitude_2,
                        double longitude_2)
{
    const auto sq      = [](double value) { return value * value; };
    const auto radians = [](double degrees) { return degrees * DEG_TO_RAD; };

    double delta             = radians(longitude_1 - longitude_2);
    const double sdlong      = std::sin(delta);
    const double cdlong      = std::cos(delta);
    latitude_1               = radians(latitude_1);
    latitude_2               = radians(latitude_2);
    const double slat1       = std::sin(latitude_1);
    const double clat1       = std::cos(latitude_1);
    const double slat2       = std::sin(latitude_2);
    const double clat2       = std::cos(latitude_2);
    delta                    = (clat1 * slat2) - (slat1 * clat2 * cdlong);
    delta                    = sq(delta) + sq(clat2 * sdlong);
    delta                    = std::sqrt(delta);
    const double denominator = (slat1 * slat2) + (clat1 * clat2 * cdlong);
    return std::atan2(delta, denominator) * EARTH_RADIUS_M;
}

void update(status_t *status, const gps_info_t &gps, uint32_t elapsed_ms)
{
    float speed_kph                = 0.0f;
    const bool signal_interruption = gps.is_valid && gps.satellites == 0;
    if (gps.satellites >= 3) {
        const float speed = gps.speed;
        speed_kph         = speed > 1.0f ? speed : 0.0f;
    }

    if (speed_kph > 0.0f || signal_interruption) {
        status->single_time_ms += elapsed_ms;
        status->total_time_ms += elapsed_ms;

        if (speed_kph > 0.0f) {
            float distance = 0.0f;
            if (status->has_position) {
                // Same argument order as X-Track GPS_GetDistanceOffset():
                // current fix first, previous fix second.
                distance = (float)distance_between(gps.latitude, gps.longitude,
                                                   status->prev_latitude, status->prev_longitude);
            }
            status->single_distance_m += distance;
            status->total_distance_m += distance;
            status->prev_latitude  = gps.latitude;
            status->prev_longitude = gps.longitude;
            status->has_position   = true;

            const float meter_per_second =
                status->single_distance_m * 1000 / (float)status->single_time_ms;
            status->avg_speed_kph = meter_per_second * 3.6f;
            if (speed_kph > status->max_speed_kph) {
                status->max_speed_kph = speed_kph;
            }
            const float calorie =
                speed_kph * WEIGHT_KG * CALORIE_COEFFICIENT * (float)elapsed_ms / 1000 / 3600;
            status->single_calorie += calorie;
        }
    }

    status->speed_kph = speed_kph;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <updates.csv>\n", argv[0]);
        return 2;
    }

    FILE *input = std::fopen(argv[1], "r");
    if (input == nullptr) {
        std::perror(argv[1]);
        return 1;
    }

    status_t status;
    uint32_t previous_ms = 0;

    std::printf("elapsed_ms,speed_kph,max_speed_kph,avg_speed_kph,single_distance_m,"
                "single_time_ms,single_calorie,total_distance_m,total_time_ms\n");

    char line[512];
    bool first_line = true;
    while (std::fgets(line, sizeof(line), input) != nullptr) {
        if (first_line) {
            first_line = false;
            if (std::strstr(line, "elapsed_ms") != nullptr) {
                continue;
            }
        }

        unsigned int elapsed_ms = 0;
        double latitude         = 0.0;
        double longitude        = 0.0;
        float speed             = 0.0f;
        int satellites          = 0;
        int is_valid            = 0;
        if (std::sscanf(line, "%u,%lf,%lf,%f,%d,%d", &elapsed_ms, &latitude, &longitude, &speed,
                        &satellites, &is_valid) != 6) {
            continue;
        }

        gps_info_t gps;
        gps.latitude   = latitude;
        gps.longitude  = longitude;
        gps.speed      = speed;
        gps.satellites = (int16_t)satellites;
        gps.is_valid   = is_valid != 0;

        // The first row is the first SportStatus update, 500 ms after init.
        update(&status, gps, elapsed_ms - previous_ms);
        previous_ms = elapsed_ms;

        std::printf("%u,%.9g,%.9g,%.9g,%.9g,%llu,%.9g,%.9g,%llu\n", elapsed_ms,
                    (double)status.speed_kph, (double)status.max_speed_kph,
                    (double)status.avg_speed_kph, (double)status.single_distance_m,
                    (unsigned long long)status.single_time_ms, (double)status.single_calorie,
                    (double)status.total_distance_m, (unsigned long long)status.total_time_ms);
    }

    std::fclose(input);
    return 0;
}
