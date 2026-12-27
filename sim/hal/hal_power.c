/**
 * @file hal_power.c
 * @brief HAL power -- simulated battery for the PC simulator
 *
 * The simulator has no battery hardware. The default runs a 100 second
 * charge/discharge cycle so the battery UI and StatusBar animation are
 * exercised. SIM_POWER_MODE selects a fixed fixture for UI verification:
 *   charging | done | discharging | no_battery | invalid
 */
#include "hal_power.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool mode_is(const char *mode)
{
    const char *text = getenv("SIM_POWER_MODE");
    return text != NULL && strcmp(text, mode) == 0;
}

static void reset_unknown(hal_power_info_t *out_info)
{
    memset(out_info, 0, sizeof(*out_info));
    out_info->percent           = -1;
    out_info->voltage_mv        = -1;
    out_info->system_voltage_mv = -1;
    out_info->vbus_voltage_mv   = -1;
}

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static int32_t battery_voltage_mv(int32_t percent)
{
    return 3300 + percent * 9;
}

static hal_power_charge_state_t charge_state_for_percent(int32_t percent)
{
    if (percent < 5) {
        return HAL_POWER_CHARGE_TRICKLE;
    }
    if (percent < 15) {
        return HAL_POWER_CHARGE_PRECHARGE;
    }
    if (percent < 80) {
        return HAL_POWER_CHARGE_CC;
    }
    return HAL_POWER_CHARGE_CV;
}

static void fill_fixed(hal_power_info_t *out_info, bool charging, bool done)
{
    out_info->valid           = 1;
    out_info->battery_present = 1;
    out_info->percent         = charging ? 63 : 47;
    if (done) {
        out_info->percent = 100;
    }
    out_info->voltage_mv     = battery_voltage_mv(out_info->percent);
    out_info->pmu_temp_valid = 1;
    out_info->pmu_temp_c_x10 = 305;

    if (done) {
        out_info->power_state       = HAL_POWER_STATE_STANDBY;
        out_info->charge_state      = HAL_POWER_CHARGE_DONE;
        out_info->usb_present       = 1;
        out_info->vbus_voltage_mv   = 5020;
        out_info->system_voltage_mv = 4050;
    } else if (charging) {
        out_info->power_state       = HAL_POWER_STATE_CHARGING;
        out_info->charge_state      = HAL_POWER_CHARGE_CC;
        out_info->usb_present       = 1;
        out_info->vbus_voltage_mv   = 5020;
        out_info->system_voltage_mv = 4050;
    } else {
        out_info->power_state       = HAL_POWER_STATE_DISCHARGING;
        out_info->charge_state      = HAL_POWER_CHARGE_NOT_CHARGING;
        out_info->usb_present       = 0;
        out_info->system_voltage_mv = out_info->voltage_mv;
    }
}

static void fill_no_battery(hal_power_info_t *out_info)
{
    out_info->valid             = 1;
    out_info->battery_present   = 0;
    out_info->usb_present       = 1;
    out_info->power_state       = HAL_POWER_STATE_STANDBY;
    out_info->charge_state      = HAL_POWER_CHARGE_NOT_CHARGING;
    out_info->vbus_voltage_mv   = 5020;
    out_info->system_voltage_mv = 4050;
    out_info->pmu_temp_valid    = 1;
    out_info->pmu_temp_c_x10    = 302;
}

static void fill_cycle(hal_power_info_t *out_info)
{
    const int32_t cycle_pos = (int32_t)((monotonic_ms() / 1000u) % 100u);
    const float t           = (float)cycle_pos / 100.0f;

    out_info->valid           = 1;
    out_info->battery_present = 1;
    out_info->pmu_temp_valid  = 1;
    out_info->pmu_temp_c_x10  = 300 + (cycle_pos % 50);

    if (t < 0.5f) {
        /* Discharging: 100% -> 0% */
        const int32_t pct           = (int32_t)((1.0f - t * 2.0f) * 100.0f + 0.5f);
        out_info->percent           = pct;
        out_info->voltage_mv        = battery_voltage_mv(pct);
        out_info->power_state       = HAL_POWER_STATE_DISCHARGING;
        out_info->charge_state      = HAL_POWER_CHARGE_NOT_CHARGING;
        out_info->usb_present       = 0;
        out_info->system_voltage_mv = out_info->voltage_mv;
    } else {
        /* Charging: 0% -> 100% */
        const int32_t pct           = (int32_t)((t - 0.5f) * 2.0f * 100.0f + 0.5f);
        out_info->percent           = pct;
        out_info->voltage_mv        = battery_voltage_mv(pct);
        out_info->power_state       = HAL_POWER_STATE_CHARGING;
        out_info->charge_state      = charge_state_for_percent(pct);
        out_info->usb_present       = 1;
        out_info->vbus_voltage_mv   = 5020;
        out_info->system_voltage_mv = 4050;
    }
}

void hal_power_get_info(hal_power_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    reset_unknown(out_info);

    if (mode_is("invalid")) {
        return;
    }
    if (mode_is("charging")) {
        fill_fixed(out_info, true, false);
        return;
    }
    if (mode_is("done")) {
        fill_fixed(out_info, false, true);
        return;
    }
    if (mode_is("discharging")) {
        fill_fixed(out_info, false, false);
        return;
    }
    if (mode_is("no_battery")) {
        fill_no_battery(out_info);
        return;
    }

    fill_cycle(out_info);
}
