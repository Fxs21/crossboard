/**
 * @file  hal_mag.h
 * @brief HAL abstraction for the magnetometer module
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Magnetometer snapshot
 *
 * valid is non-zero when a sample is available. heading_deg is the compass
 * heading in degrees (0..360), and x/y/z are the raw or calibrated field
 * components in the platform's documented unit.
 */
typedef struct {
    uint8_t valid;
    float heading_deg;
    int32_t x;
    int32_t y;
    int32_t z;
} hal_mag_info_t;

/**
 * @brief  Initialize the HAL magnetometer module
 */
void hal_mag_init(void);

/**
 * @brief  Read the latest magnetometer sample
 * @param  out_info: Output structure filled with the sample, zeroed when unavailable
 */
void hal_mag_get_info(hal_mag_info_t *out_info);

#ifdef __cplusplus
}
#endif
