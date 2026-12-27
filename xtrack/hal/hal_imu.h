/**
 * @file  hal_imu.h
 * @brief HAL abstraction for the IMU module
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  IMU sensor snapshot
 *
 * valid is non-zero only when a fresh sample was read successfully. The
 * acceleration is in m/s^2 and the angular rate is in rad/s.
 */
typedef struct {
    uint8_t valid;
    uint8_t steps_valid;
    uint32_t steps;
    float accel_mps2_x;
    float accel_mps2_y;
    float accel_mps2_z;
    float gyro_rads_x;
    float gyro_rads_y;
    float gyro_rads_z;
} hal_imu_info_t;

/**
 * @brief  Initialize the HAL IMU module
 */
void hal_imu_init(void);

/**
 * @brief  Read the latest IMU sample
 * @param  out_info: Output structure filled with the sample, zeroed when unavailable
 */
void hal_imu_get_info(hal_imu_info_t *out_info);

#ifdef __cplusplus
}
#endif
