#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct axp2101_t *axp2101_handle_t;

typedef enum {
    AXP2101_CHARGE_STATE_TRICKLE = 0,
    AXP2101_CHARGE_STATE_PRECHARGE,
    AXP2101_CHARGE_STATE_CONSTANT_CURRENT,
    AXP2101_CHARGE_STATE_CONSTANT_VOLTAGE,
    AXP2101_CHARGE_STATE_DONE,
    AXP2101_CHARGE_STATE_NOT_CHARGING,
    AXP2101_CHARGE_STATE_UNKNOWN,
} axp2101_charge_state_t;

typedef enum {
    AXP2101_POWER_STATE_STANDBY = 0,
    AXP2101_POWER_STATE_CHARGING,
    AXP2101_POWER_STATE_DISCHARGING,
    AXP2101_POWER_STATE_UNKNOWN,
} axp2101_power_state_t;

typedef uint32_t axp2101_event_t;

#define AXP2101_EVENT_NONE            0u
#define AXP2101_EVENT_VBUS_INSERT     (1u << 0)
#define AXP2101_EVENT_VBUS_REMOVE     (1u << 1)
#define AXP2101_EVENT_BATTERY_INSERT  (1u << 2)
#define AXP2101_EVENT_BATTERY_REMOVE  (1u << 3)
#define AXP2101_EVENT_CHARGE_START    (1u << 4)
#define AXP2101_EVENT_CHARGE_DONE     (1u << 5)
#define AXP2101_EVENT_POWER_KEY_SHORT (1u << 6)
#define AXP2101_EVENT_POWER_KEY_LONG  (1u << 7)

typedef struct {
    i2c_master_dev_handle_t dev;
} axp2101_config_t;

// Same grouping as bsp_pmu_status_t so the board port maps field for field.
// Fields that do not apply are -1.
typedef struct {
    bool vbus_good;                  // REG00H[5]
    int vbus_voltage_mv;             // REG38H/39H, -1 when VBUS is not good.
    int system_voltage_mv;           // REG3AH/3BH.
} axp2101_supply_t;

typedef struct {
    bool present;                    // REG00H[3]
    int percent;                     // REGA4H, -1 when no battery. Reads 0
                                     // until the gauge has learned the battery.
    int voltage_mv;                  // REG34H/35H, -1 when no battery.
} axp2101_battery_t;

typedef struct {
    axp2101_power_state_t power_state;    // REG01H[6:5]
    axp2101_charge_state_t charge_state;  // REG01H[2:0]
} axp2101_charger_t;

typedef struct {
    // False when the die temperature ADC has not produced a valid reading yet
    // (the channel reads 0 right after open, and the datasheet's TJ range is
    // -40..125 C, so anything outside that is not a real temperature).
    bool valid;
    float celsius;                   // REG3CH/3DH, -1.0f when invalid.
} axp2101_temperature_t;

typedef struct {
    axp2101_supply_t supply;
    axp2101_battery_t battery;
    axp2101_charger_t charger;
    axp2101_temperature_t temperature;
} axp2101_status_t;

esp_err_t axp2101_open(const axp2101_config_t *cfg, axp2101_handle_t *handle_out);
esp_err_t axp2101_close(axp2101_handle_t handle);
esp_err_t axp2101_enable_adc(axp2101_handle_t handle);
esp_err_t axp2101_disable_ts_adc(axp2101_handle_t handle);
esp_err_t axp2101_enable_gauge(axp2101_handle_t handle);
esp_err_t axp2101_enable_irqs(axp2101_handle_t handle);
esp_err_t axp2101_get_status(axp2101_handle_t handle, axp2101_status_t *status_out);
esp_err_t axp2101_get_events(axp2101_handle_t handle, axp2101_event_t *events_out, bool clear);
esp_err_t axp2101_power_off(axp2101_handle_t handle);

#ifdef __cplusplus
}
#endif
