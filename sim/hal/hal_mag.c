/**
 * @file hal_mag.c
 * @brief HAL magnetometer -- simulated compass for the PC simulator
 *
 * The simulator has no magnetometer hardware. The default provides a slowly
 * rotating compass and synthetic field values so the MAG card can be tested.
 * SIM_MAG_MODE=invalid makes the module report no sample.
 */
#include "hal_mag.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool mode_is(const char *mode)
{
    const char *text = getenv("SIM_MAG_MODE");
    return text != NULL && strcmp(text, mode) == 0;
}

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void hal_mag_init(void)
{
}

void hal_mag_get_info(hal_mag_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (mode_is("invalid")) {
        return;
    }

    const uint64_t elapsed = monotonic_ms() % 60000u;
    const int32_t angle    = (int32_t)((elapsed / 100u) % 3600u);
    out_info->valid        = 1;
    out_info->heading_deg  = (float)angle / 10.0f;
    out_info->x            = (int32_t)((elapsed / 40u) % 1001u) - 500;
    out_info->y            = (int32_t)((elapsed / 60u) % 1001u) - 500;
    out_info->z            = (int32_t)((elapsed / 80u) % 1001u) - 500;
}
