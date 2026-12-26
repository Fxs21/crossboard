#include "sport_status_calc.h"

#include <math.h>
#include <string.h>

#define WEIGHT_KG           65.0f
#define CALORIE_COEFFICIENT 0.5f
#define EARTH_RADIUS_M      6371009.0
// Match the upstream ArduinoAPI DEG_TO_RAD macro, which is a float constant.
#define DEGREES_TO_RADIANS 0.017453292519943295769236907684886f

double sport_status_calc_distance_m(double latitude_1, double longitude_1, double latitude_2,
                                    double longitude_2)
{
    // Same spherical formula and radius as X-Track TinyGPS++ distanceBetween().
    double delta                     = (longitude_1 - longitude_2) * DEGREES_TO_RADIANS;
    const double sin_delta_longitude = sin(delta);
    const double cos_delta_longitude = cos(delta);

    latitude_1 = latitude_1 * DEGREES_TO_RADIANS;
    latitude_2 = latitude_2 * DEGREES_TO_RADIANS;

    const double sin_latitude_1 = sin(latitude_1);
    const double cos_latitude_1 = cos(latitude_1);
    const double sin_latitude_2 = sin(latitude_2);
    const double cos_latitude_2 = cos(latitude_2);

    delta =
        (cos_latitude_1 * sin_latitude_2) - (sin_latitude_1 * cos_latitude_2 * cos_delta_longitude);
    delta = delta * delta +
            (cos_latitude_2 * sin_delta_longitude) * (cos_latitude_2 * sin_delta_longitude);
    delta = sqrt(delta);

    const double denominator =
        (sin_latitude_1 * sin_latitude_2) + (cos_latitude_1 * cos_latitude_2 * cos_delta_longitude);
    return atan2(delta, denominator) * EARTH_RADIUS_M;
}

void sport_status_calc_init(sport_status_calc_t *calc)
{
    if (calc == NULL) {
        return;
    }
    memset(calc, 0, sizeof(*calc));
}

uint32_t sport_status_calc_elapsed_ms(uint32_t now_ms, uint32_t last_ms)
{
    return now_ms - last_ms;
}

void sport_status_calc_update(sport_status_calc_t *calc, const hal_gps_info_t *gps,
                              uint32_t elapsed_ms)
{
    if (calc == NULL || gps == NULL) {
        return;
    }

    sport_status_t *status         = &calc->status;
    float speed_kph                = 0.0f;
    const bool signal_interruption = gps->is_valid && gps->satellites == 0;

    if (gps->satellites >= 3) {
        const float speed = gps->speed;
        speed_kph         = speed > 1.0f ? speed : 0.0f;
    }

    if (speed_kph > 0.0f || signal_interruption) {
        status->single_time_ms += elapsed_ms;
        status->total_time_ms += elapsed_ms;

        if (speed_kph > 0.0f) {
            if (calc->has_position) {
                // Argument order follows upstream GPS_GetDistanceOffset(): new
                // fix first, previous fix second.
                const double distance_m = sport_status_calc_distance_m(
                    gps->latitude, gps->longitude, calc->prev_latitude, calc->prev_longitude);
                status->single_distance_m += (float)distance_m;
                status->total_distance_m += (float)distance_m;
            }
            calc->prev_latitude  = gps->latitude;
            calc->prev_longitude = gps->longitude;
            calc->has_position   = true;

            if (status->single_time_ms > 0) {
                const float meter_per_second =
                    status->single_distance_m * 1000.0f / (float)status->single_time_ms;
                status->avg_speed_kph = meter_per_second * 3.6f;
            }
            if (speed_kph > status->max_speed_kph) {
                status->max_speed_kph = speed_kph;
            }
            status->single_calorie +=
                speed_kph * WEIGHT_KG * CALORIE_COEFFICIENT * (float)elapsed_ms / 1000.0f / 3600.0f;
        }
    }

    status->speed_kph = speed_kph;
}
