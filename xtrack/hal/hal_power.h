/**
 * @file  hal_power.h
 * @brief HAL abstraction for power/battery module
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HAL_POWER_STATE_UNKNOWN = 0,
    HAL_POWER_STATE_STANDBY,
    HAL_POWER_STATE_CHARGING,
    HAL_POWER_STATE_DISCHARGING,
} hal_power_state_t;

typedef enum {
    HAL_POWER_CHARGE_UNKNOWN = 0,
    HAL_POWER_CHARGE_TRICKLE,
    HAL_POWER_CHARGE_PRECHARGE,
    HAL_POWER_CHARGE_CC,
    HAL_POWER_CHARGE_CV,
    HAL_POWER_CHARGE_DONE,
    HAL_POWER_CHARGE_NOT_CHARGING,
} hal_power_charge_state_t;

/**
 * @brief  Power/Battery information structure
 *
 * Fields that do not apply are -1, so a caller can distinguish an unknown
 * reading from a real zero.  valid reports whether the board status was read.
 * PMU temperature is the charger die temperature, not the battery temperature.
 */
typedef struct {
    uint8_t valid;                         /**< Non-zero if the status read succeeded */
    uint8_t battery_present;               /**< Non-zero if a battery is detected */
    uint8_t usb_present;                   /**< Non-zero if external USB power is valid */
    hal_power_state_t power_state;         /**< Current charge/discharge direction */
    hal_power_charge_state_t charge_state; /**< Charger cycle stage */
    int32_t percent;                       /**< Gauge estimate 0..100, -1 unknown */
    int32_t voltage_mv;                    /**< Battery voltage in mV, -1 unknown */
    int32_t system_voltage_mv;             /**< System voltage in mV, -1 unknown */
    int32_t vbus_voltage_mv;               /**< USB voltage in mV, -1 unknown */
    uint8_t pmu_temp_valid;                /**< Non-zero if PMU temp reading is valid */
    int32_t pmu_temp_c_x10;                /**< PMU die temperature in 0.1 C */
} hal_power_info_t;

/**
 * @brief  Get current power/battery status
 * @param  out_info: Output structure filled with current power data
 */
void hal_power_get_info(hal_power_info_t *out_info);

#ifdef __cplusplus
}
#endif
