/**
 * @file hal_imu.c
 * @brief HAL IMU -- simulated motion sample for the PC simulator
 *
 * The simulator has no IMU hardware. The default provides synthetic accel,
 * gyro and step data so the IMU card can be tested. SIM_IMU_MODE=invalid
 * makes the module report no sample.
 */
#include "hal_imu.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool mode_is(const char *mode)
{
    const char *text = getenv("SIM_IMU_MODE");
    return text != NULL && strcmp(text, mode) == 0;
}

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void hal_imu_init(void)
{
}

void hal_imu_get_info(hal_imu_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (mode_is("invalid")) {
        return;
    }

    const uint64_t elapsed = monotonic_ms();
    const float t          = (float)(elapsed % 60000u) / 1000.0f;

    out_info->valid        = 1;
    out_info->steps_valid  = 1;
    out_info->steps        = (uint32_t)((elapsed / 700u) % 10000u);
    out_info->accel_mps2_x = 0.50f * sinf(t * 0.9f);
    out_info->accel_mps2_y = 0.40f * cosf(t * 1.3f);
    out_info->accel_mps2_z = 9.81f + 0.20f * sinf(t * 2.0f);
    out_info->gyro_rads_x  = 0.05f * sinf(t * 1.1f);
    out_info->gyro_rads_y  = 0.06f * cosf(t * 0.7f);
    out_info->gyro_rads_z  = 0.04f * sinf(t * 1.7f);
}
