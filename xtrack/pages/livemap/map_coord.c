#include "map_coord.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PI                     3.14159265358979323846
#define EARTH_SEMI_MAJOR       6378245.0
#define EARTH_ECCENTRICITY_2   0.00669342162296594323
#define MERCATOR_MAX_LATITUDE  85.05112878
#define MERCATOR_MIN_LONGITUDE -180.0
#define MERCATOR_MAX_LONGITUDE 180.0

static double transform_latitude(double x, double y)
{
    double ret = -100.0 + 2.0 * x + 3.0 * y + 0.2 * y * y + 0.1 * x * y + 0.2 * sqrt(fabs(x));
    ret += (20.0 * sin(6.0 * x * PI) + 20.0 * sin(2.0 * x * PI)) * 2.0 / 3.0;
    ret += (20.0 * sin(y * PI) + 40.0 * sin(y / 3.0 * PI)) * 2.0 / 3.0;
    ret += (160.0 * sin(y / 12.0 * PI) + 320.0 * sin(y * PI / 30.0)) * 2.0 / 3.0;
    return ret;
}

static double transform_longitude(double x, double y)
{
    double ret = 300.0 + x + 2.0 * y + 0.1 * x * x + 0.1 * x * y + 0.1 * sqrt(fabs(x));
    ret += (20.0 * sin(6.0 * x * PI) + 20.0 * sin(2.0 * x * PI)) * 2.0 / 3.0;
    ret += (20.0 * sin(x * PI) + 40.0 * sin(x / 3.0 * PI)) * 2.0 / 3.0;
    ret += (150.0 * sin(x / 12.0 * PI) + 300.0 * sin(x / 30.0 * PI)) * 2.0 / 3.0;
    return ret;
}

void map_coord_wgs84_to_gcj(double latitude, double longitude, double *out_latitude,
                            double *out_longitude)
{
    double delta_latitude  = transform_latitude(longitude - 105.0, latitude - 35.0);
    double delta_longitude = transform_longitude(longitude - 105.0, latitude - 35.0);
    double radians         = latitude / 180.0 * PI;
    double magic           = sin(radians);
    magic                  = 1.0 - EARTH_ECCENTRICITY_2 * magic * magic;
    double sqrt_magic      = sqrt(magic);

    delta_latitude = (delta_latitude * 180.0) / ((EARTH_SEMI_MAJOR * (1.0 - EARTH_ECCENTRICITY_2)) /
                                                 (magic * sqrt_magic) * PI);
    delta_longitude =
        (delta_longitude * 180.0) / (EARTH_SEMI_MAJOR / sqrt_magic * cos(radians) * PI);

    if (out_latitude != NULL) {
        *out_latitude = latitude + delta_latitude;
    }
    if (out_longitude != NULL) {
        *out_longitude = longitude + delta_longitude;
    }
}

static double clip(double value, double minimum, double maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

void map_coord_to_pixel(double latitude, double longitude, int level, bool wgs84, int32_t *out_x,
                        int32_t *out_y)
{
    if (!wgs84) {
        double transformed_latitude;
        double transformed_longitude;
        map_coord_wgs84_to_gcj(latitude, longitude, &transformed_latitude, &transformed_longitude);
        latitude  = transformed_latitude;
        longitude = transformed_longitude;
    }

    latitude  = clip(latitude, -MERCATOR_MAX_LATITUDE, MERCATOR_MAX_LATITUDE);
    longitude = clip(longitude, MERCATOR_MIN_LONGITUDE, MERCATOR_MAX_LONGITUDE);

    const double map_size  = (double)(256u << (unsigned)level);
    const double x         = (longitude + 180.0) / 360.0 * map_size;
    const double sin_lat   = sin(latitude * PI / 180.0);
    const double y         = (0.5 - log((1.0 + sin_lat) / (1.0 - sin_lat)) / (4.0 * PI)) * map_size;
    const double max_pixel = map_size - 1.0;

    if (out_x != NULL) {
        *out_x = (int32_t)clip(x + 0.5, 0.0, max_pixel);
    }
    if (out_y != NULL) {
        *out_y = (int32_t)clip(y + 0.5, 0.0, max_pixel);
    }
}
