// example: bsp_pmu —— 读电源管理芯片状态.
//
// 演示:
//   1. 读一次状态: VBUS / 电池 / 充电阶段 / 各路电压 / 芯片温度
//   2. 读一次锁存事件 (插拔 USB、电池、电源键)
//   3. 演示 clear 参数: clear=false 只查看不清, clear=true 看一次就清掉
//
// 两个需要注意的地方:
//   - open 之后 ADC 字段 (电压/温度) 可能短暂读到 0, 要轮询到合理再判断.
//     这个 example 里轮询 10 次直到 supply.system_voltage_mv > 0.
//   - bsp_pmu_power_off() 会真的断电, 断电后只能靠电源键重新开机,
//     所以本 example 不调用它 (要试的话自己取消下面那段注释).
//
// 只有 AuraS3 有 PMU; DoerS3 的 bsp_pmu_* 返回 ESP_ERR_NOT_SUPPORTED.

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include "bsp_pmu.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_pmu";

static const char *power_state_name(bsp_pmu_power_state_t s)
{
    switch (s) {
    case BSP_PMU_POWER_STATE_STANDBY: return "standby";
    case BSP_PMU_POWER_STATE_CHARGING: return "charging";
    case BSP_PMU_POWER_STATE_DISCHARGING: return "discharging";
    default: return "unknown";
    }
}

static const char *charge_state_name(bsp_pmu_charge_state_t s)
{
    switch (s) {
    case BSP_PMU_CHARGE_STATE_TRICKLE: return "trickle";
    case BSP_PMU_CHARGE_STATE_PRECHARGE: return "precharge";
    case BSP_PMU_CHARGE_STATE_CONSTANT_CURRENT: return "constant current";
    case BSP_PMU_CHARGE_STATE_CONSTANT_VOLTAGE: return "constant voltage";
    case BSP_PMU_CHARGE_STATE_DONE: return "done";
    case BSP_PMU_CHARGE_STATE_NOT_CHARGING: return "not charging";
    default: return "unknown";
    }
}

static void print_events(bsp_pmu_event_t events)
{
    if (events == BSP_PMU_EVENT_NONE) {
        ESP_LOGI(TAG, "events: none");
        return;
    }
    ESP_LOGI(TAG, "events: 0x%08" PRIx32, (uint32_t)events);
    if (events & BSP_PMU_EVENT_VBUS_INSERT) {
        ESP_LOGI(TAG, "  - vbus insert");
    }
    if (events & BSP_PMU_EVENT_VBUS_REMOVE) {
        ESP_LOGI(TAG, "  - vbus remove");
    }
    if (events & BSP_PMU_EVENT_BATTERY_INSERT) {
        ESP_LOGI(TAG, "  - battery insert");
    }
    if (events & BSP_PMU_EVENT_BATTERY_REMOVE) {
        ESP_LOGI(TAG, "  - battery remove");
    }
    if (events & BSP_PMU_EVENT_CHARGE_START) {
        ESP_LOGI(TAG, "  - charge start");
    }
    if (events & BSP_PMU_EVENT_CHARGE_DONE) {
        ESP_LOGI(TAG, "  - charge done");
    }
    if (events & BSP_PMU_EVENT_POWER_KEY_SHORT) {
        ESP_LOGI(TAG, "  - power key short press");
    }
    if (events & BSP_PMU_EVENT_POWER_KEY_LONG) {
        ESP_LOGI(TAG, "  - power key long press");
    }
}

// ADC 背后是分压网络, open 之后第一次转换可能还没完成; 轮询到合理为止.
static bool wait_for_adc(bsp_pmu_handle_t handle, bsp_pmu_status_t *status)
{
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (bsp_pmu_get_status(handle, status) != ESP_OK) {
            return false;
        }
        if (status->supply.system_voltage_mv > 0) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return false;
}

void app_main(void)
{
    const bsp_pmu_desc_t *desc = bsp_pmu_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no PMU on this board");
        return;
    }
    ESP_LOGI(TAG, "pmu: %s", desc->model != NULL ? desc->model : "unknown");

    bsp_pmu_handle_t handle = NULL;
    esp_err_t ret = bsp_pmu_open(&handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    // ---- 1. 状态 ----
    bsp_pmu_status_t status = {0};
    if (!wait_for_adc(handle, &status)) {
        ESP_LOGW(TAG, "ADC never settled; voltage fields may read 0");
    }
    ESP_LOGI(TAG, "supply:      vbus_good=%d vbus=%.3f V sys=%.3f V",
             status.supply.vbus_good,
             (double)status.supply.vbus_voltage_mv / 1000.0,
             (double)status.supply.system_voltage_mv / 1000.0);
    ESP_LOGI(TAG, "battery:     present=%d %d%% %.3f V", status.battery.present,
             status.battery.percent, (double)status.battery.voltage_mv / 1000.0);
    ESP_LOGI(TAG, "power state: %s", power_state_name(status.charger.power_state));
    ESP_LOGI(TAG, "charge state:%s", charge_state_name(status.charger.charge_state));
    // 温度必须看 valid: 刚 open 时 ADC 还没转换完, celsius 会是 -1
    if (status.temperature.valid) {
        ESP_LOGI(TAG, "die temp:    %.2f C", (double)status.temperature.celsius);
    } else {
        ESP_LOGI(TAG, "die temp:    not ready yet (temperature.valid=false)");
    }

    // ---- 2. 事件 (只看, 不清) ----
    // clear=false 只查看当前锁存位, 不消费; 可以反复读.
    bsp_pmu_event_t events = 0;
    if (bsp_pmu_get_events(handle, &events, false) == ESP_OK) {
        ESP_LOGI(TAG, "peek events (clear=false):");
        print_events(events);
    }

    // ---- 3. 事件 (读后清) ----
    // clear=true 消费本次返回的锁存位; 之后再读同一批事件就没了.
    if (bsp_pmu_get_events(handle, &events, true) == ESP_OK) {
        ESP_LOGI(TAG, "consumed events (clear=true):");
        print_events(events);
    }
    if (bsp_pmu_get_events(handle, &events, false) == ESP_OK) {
        ESP_LOGI(TAG, "events after consuming:");
        print_events(events);
    }

    // ---- 可选: 断电验证 ----
    // 解除下面的注释后, 调用成功会立刻切断整板电源, 之后只能按电源键重启.
    // 这是用来验证 PMU 能不能真的断电的, 不要在正常的例程里随手打开.
    //
    // ESP_LOGW(TAG, "cutting power in 3 s; the board will need a power key press to come back");
    // vTaskDelay(pdMS_TO_TICKS(3000));
    // (void)bsp_pmu_power_off(handle);
    // ESP_LOGW(TAG, "still running after power_off; the rail did not cut");

    (void)bsp_pmu_close(handle);
    ESP_LOGI(TAG, "done");
}
