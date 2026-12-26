#include "hal_power.h"

#include <string.h>

#include "bsp_pmu.h"
#include "esp_log.h"

#define TAG "hal_power"

static bsp_pmu_handle_t s_pmu;
static bool s_pmu_checked;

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
    memset(out_info, 0, sizeof(*out_info));
    ensure_open();

    if (s_pmu == NULL) {
        return;
    }

    bsp_pmu_status_t status;
    if (bsp_pmu_get_status(s_pmu, &status) != ESP_OK) {
        return;
    }

    if (status.battery.voltage_mv > 0) {
        out_info->voltage = (uint16_t)status.battery.voltage_mv;
    }
    if (status.battery.percent >= 0 && status.battery.percent <= 100) {
        out_info->percentage = (uint8_t)status.battery.percent;
    }
    out_info->is_charging = status.charger.power_state == BSP_PMU_POWER_STATE_CHARGING ? 1 : 0;
}
