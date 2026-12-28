/**
 * @file  map_coord.h
 * @brief Offline map coordinate conversion
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Convert WGS84 coordinates to GCJ-02 coordinates
 * @param  latitude: WGS84 latitude in degrees
 * @param  longitude: WGS84 longitude in degrees
 * @param  out_latitude: GCJ-02 latitude output
 * @param  out_longitude: GCJ-02 longitude output
 */
void map_coord_wgs84_to_gcj(double latitude, double longitude, double *out_latitude,
                            double *out_longitude);

/**
 * @brief  Convert geographic coordinates to map pixels at a zoom level
 * @param  latitude: Latitude in degrees
 * @param  longitude: Longitude in degrees
 * @param  level: Zoom level, 0..18
 * @param  wgs84: Non-zero if tiles use WGS84, zero for GCJ-02
 * @param  out_x: Map pixel X output (origin at north-west corner)
 * @param  out_y: Map pixel Y output (origin at north-west corner)
 * @note   Pixel coordinates are rounded to integers like the upstream TileSystem.
 */
void map_coord_to_pixel(double latitude, double longitude, int level, bool wgs84, int32_t *out_x,
                        int32_t *out_y);

#ifdef __cplusplus
}
#endif
