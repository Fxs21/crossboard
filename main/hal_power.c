#include "hal_power.h"

#include <string.h>

#include "bsp_pmu.h"
#include "esp_log.h"

#define TAG "hal_power"

static bsp_pmu_handle_t s_pmu;
static bool s_pmu_checked;

static void reset_info(hal_power_info_t *info)
{
    memset(info, 0, sizeof(*info));
    info->power_state       = HAL_POWER_STATE_UNKNOWN;
    info->charge_state      = HAL_POWER_CHARGE_UNKNOWN;
    info->percent           = -1;
    info->voltage_mv        = -1;
    info->system_voltage_mv = -1;
    info->vbus_voltage_mv   = -1;
}

static hal_power_state_t map_power_state(bsp_pmu_power_state_t state)
{
    switch (state) {
    case BSP_PMU_POWER_STATE_STANDBY:
        return HAL_POWER_STATE_STANDBY;
    case BSP_PMU_POWER_STATE_CHARGING:
        return HAL_POWER_STATE_CHARGING;
    case BSP_PMU_POWER_STATE_DISCHARGING:
        return HAL_POWER_STATE_DISCHARGING;
    default:
        return HAL_POWER_STATE_UNKNOWN;
    }
}

static hal_power_charge_state_t map_charge_state(bsp_pmu_charge_state_t state)
{
    switch (state) {
    case BSP_PMU_CHARGE_STATE_TRICKLE:
        return HAL_POWER_CHARGE_TRICKLE;
    case BSP_PMU_CHARGE_STATE_PRECHARGE:
        return HAL_POWER_CHARGE_PRECHARGE;
    case BSP_PMU_CHARGE_STATE_CONSTANT_CURRENT:
        return HAL_POWER_CHARGE_CC;
    case BSP_PMU_CHARGE_STATE_CONSTANT_VOLTAGE:
        return HAL_POWER_CHARGE_CV;
    case BSP_PMU_CHARGE_STATE_DONE:
        return HAL_POWER_CHARGE_DONE;
    case BSP_PMU_CHARGE_STATE_NOT_CHARGING:
        return HAL_POWER_CHARGE_NOT_CHARGING;
    default:
        return HAL_POWER_CHARGE_UNKNOWN;
    }
}

static int32_t temperature_to_tenths(float celsius)
{
    return (int32_t)(celsius * 10.0f + (celsius >= 0.0f ? 0.5f : -0.5f));
}

static void ensure_open(void)
{
    if (s_pmu_checked) {
        return;
    }
    s_pmu_checked = true;

    const bsp_pmu_desc_t *desc = bsp_pmu_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no PMU on this board");
        return;
    }

    esp_err_t ret = bsp_pmu_open(&s_pmu);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "PMU open failed: %s", esp_err_to_name(ret));
        s_pmu = NULL;
    }
}

void hal_power_get_info(hal_power_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    reset_info(out_info);
    ensure_open();

    if (s_pmu == NULL) {
        return;
    }

    bsp_pmu_status_t status;
    if (bsp_pmu_get_status(s_pmu, &status) != ESP_OK) {
        return;
    }

    out_info->valid           = 1;
    out_info->battery_present = status.battery.present ? 1 : 0;
    out_info->usb_present     = status.supply.vbus_good ? 1 : 0;
    out_info->power_state     = map_power_state(status.charger.power_state);
    out_info->charge_state    = map_charge_state(status.charger.charge_state);

    if (status.battery.present) {
        if (status.battery.percent >= 0 && status.battery.percent <= 100) {
            out_info->percent = status.battery.percent;
        }
        if (status.battery.voltage_mv > 0) {
            out_info->voltage_mv = status.battery.voltage_mv;
        }
    }
    if (status.supply.system_voltage_mv > 0) {
        out_info->system_voltage_mv = status.supply.system_voltage_mv;
    }
    if (status.supply.vbus_good && status.supply.vbus_voltage_mv > 0) {
        out_info->vbus_voltage_mv = status.supply.vbus_voltage_mv;
    }
    if (status.temperature.valid) {
        out_info->pmu_temp_valid = 1;
        out_info->pmu_temp_c_x10 = temperature_to_tenths(status.temperature.celsius);
    }
}
