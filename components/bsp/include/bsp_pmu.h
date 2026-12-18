#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bsp_pmu_t *bsp_pmu_handle_t;

// Battery current direction (AXP2101 REG01H[6:5] on the current board).
typedef enum {
    BSP_PMU_POWER_STATE_UNKNOWN = 0,
    BSP_PMU_POWER_STATE_STANDBY,
    BSP_PMU_POWER_STATE_CHARGING,
    BSP_PMU_POWER_STATE_DISCHARGING,
} bsp_pmu_power_state_t;

typedef enum {
    BSP_PMU_CHARGE_STATE_UNKNOWN = 0,
    BSP_PMU_CHARGE_STATE_TRICKLE,
    BSP_PMU_CHARGE_STATE_PRECHARGE,
    BSP_PMU_CHARGE_STATE_CONSTANT_CURRENT,
    BSP_PMU_CHARGE_STATE_CONSTANT_VOLTAGE,
    BSP_PMU_CHARGE_STATE_DONE,
    BSP_PMU_CHARGE_STATE_NOT_CHARGING,
} bsp_pmu_charge_state_t;

// Latched events. get_events() maps the board PMU's event sources onto these
// bits; sources a board does not have are never reported.
typedef uint32_t bsp_pmu_event_t;

// Anonymous enum, not a named one: the values are a bitmask, so callers combine
// them with | and & and the result is a plain bsp_pmu_event_t. A named enum
// would force a cast on every combination. An enum beats #define here because
// the constants keep their names in a debugger.
enum {
    BSP_PMU_EVENT_NONE             = 0u,
    BSP_PMU_EVENT_VBUS_INSERT     = (1u << 0),
    BSP_PMU_EVENT_VBUS_REMOVE     = (1u << 1),
    BSP_PMU_EVENT_BATTERY_INSERT  = (1u << 2),
    BSP_PMU_EVENT_BATTERY_REMOVE  = (1u << 3),
    BSP_PMU_EVENT_CHARGE_START    = (1u << 4),
    BSP_PMU_EVENT_CHARGE_DONE     = (1u << 5),
    BSP_PMU_EVENT_POWER_KEY_SHORT = (1u << 6),
    BSP_PMU_EVENT_POWER_KEY_LONG  = (1u << 7),
};

typedef struct {
    bool present;
    const char *model;
} bsp_pmu_desc_t;

// Supply rails. Fields that do not apply are -1, so a single comparison
// tells "zero volts" from "no reading".
typedef struct {
    bool vbus_good;                  // External supply is within the valid range.
    int vbus_voltage_mv;             // -1 when VBUS is not good.
    int system_voltage_mv;           // -1 when unavailable.
} bsp_pmu_supply_t;

typedef struct {
    bool present;
    int percent;                     // 0..100, -1 when no battery.
                                     // Fuel gauge estimate, with the quirks
                                     // that come with one:
                                     //  - reads 0 until the gauge has learned
                                     //    the battery, so 0 does not mean empty
                                     //  - reinserting the battery makes the
                                     //    gauge learn again (observed 100% ->
                                     //    71% -> 100%); a power cycle with the
                                     //    battery kept connected leaves the
                                     //    estimate alone (100% across two)
                                     // Treat it as an estimate; use voltage_mv
                                     // when a trustworthy number is needed.
    int voltage_mv;                  // -1 when no battery.
} bsp_pmu_battery_t;

typedef struct {
    bsp_pmu_power_state_t power_state;    // Which way current flows now.
    bsp_pmu_charge_state_t charge_state;  // Where the charger is in its cycle.
} bsp_pmu_charger_t;

typedef struct {
    // The die temperature ADC needs time after open(); until it has produced a
    // plausible reading, valid is false and celsius is -1. Check the flag
    // rather than the value.
    bool valid;
    float celsius;                   // -1.0f when invalid.
} bsp_pmu_temperature_t;

typedef struct {
    bsp_pmu_supply_t supply;
    bsp_pmu_battery_t battery;
    bsp_pmu_charger_t charger;
    bsp_pmu_temperature_t temperature;
} bsp_pmu_status_t;

const bsp_pmu_desc_t *bsp_pmu_get_desc(void);

// On failure, *handle_out is set to NULL after handle_out is validated.
esp_err_t bsp_pmu_open(bsp_pmu_handle_t *handle_out);
esp_err_t bsp_pmu_close(bsp_pmu_handle_t handle);

// Read the current status.
//
// The ADC-backed voltages can read 0 for a short time after open() until the
// first conversion completes. The die temperature is stricter about it: this
// function reports temperature.valid == false and temperature.celsius == -1 until
// the channel produces a reading inside the datasheet range, so callers do not
// have to guess whether a number means anything.
//
// A successful call means the I2C conversation worked, not that every reading
// is meaningful: use the -1 sentinels and temperature.valid to tell.
esp_err_t bsp_pmu_get_status(bsp_pmu_handle_t handle, bsp_pmu_status_t *status_out);

// Read the latched events. clear=true consumes exactly the latches returned by
// this call; bits set after the snapshot stay pending for the next call.
esp_err_t bsp_pmu_get_events(bsp_pmu_handle_t handle, bsp_pmu_event_t *events_out, bool clear);

// Power off the system (AXP2101 REG10H[0] on the current board).
//
// This is not a full power cut: every rail goes down except RTCLDO, which keeps
// an RTC running from the battery at roughly 40 uA. On success the system loses
// power, so the function may not return. On the current board a short press of
// the POK (KEY2/PWR) key powers it back on; plugging in USB does not restart it
// on its own. Boards without a controllable PMU return ESP_ERR_NOT_SUPPORTED.
esp_err_t bsp_pmu_power_off(bsp_pmu_handle_t handle);

#ifdef __cplusplus
}
#endif
