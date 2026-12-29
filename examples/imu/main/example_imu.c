// example: bsp_imu —— 读加速度 / 角速度 / 温度.
//
// 演示:
//   1. 用 desc 判断板上有无 IMU (present=false 时直接返回, 不要硬 open)
//   2. open 之后先用 is_data_ready() 把关, 再 read()
//   3. 连续采样, 打印合加速度 / 合角速度 / 温度 / 采样计数
//
// 关键约定: open() 只保证"配置完成 + 单位固定", 不保证第一个样本已经就绪.
// 所以开放之后立刻 read() 可能拿到零值; 必须先用 is_data_ready() 等就绪.
//
// 单位: 加速度 m/s^2, 角速度 rad/s, 温度摄氏度. timestamp_ticks 是传感器
// 样本计数, 不是时间单位 (速率等于配置的 ODR).

#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "bsp_imu.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_imu";

#define SAMPLE_COUNT 10
// 等首个样本的上限; ODR 1000 Hz, 通常几毫秒就有.
#define FIRST_SAMPLE_WAIT_MS 200

static float vector_length(float x, float y, float z)
{
    return sqrtf(x * x + y * y + z * z);
}

// 等第一个样本就绪, 并把过程打出来.
//
// 用 esp_timer 按真实时间算期限, 不用循环计数.
// 原因: vTaskDelay() 的精度是一个 FreeRTOS tick, 而 tick 由 CONFIG_FREERTOS_HZ
// 决定. 在默认的 100 Hz 下 1 tick = 10 ms, 所以 pdMS_TO_TICKS(5) 会被截断成 0,
// vTaskDelay(0) 不睡 —— 循环会在几毫秒内空转完, 误报"没有样本".
static bool wait_first_sample(bsp_imu_handle_t imu)
{
    const int64_t start_us = esp_timer_get_time();
    for (;;) {
        bool ready = false;
        if (bsp_imu_is_data_ready(imu, &ready) != ESP_OK) {
            return false;
        }
        if (ready) {
            ESP_LOGI(TAG, "first sample ready after %lld ms",
                     (long long)((esp_timer_get_time() - start_us) / 1000));
            return true;
        }
        if ((esp_timer_get_time() - start_us) / 1000 >= FIRST_SAMPLE_WAIT_MS) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    ESP_LOGW(TAG, "no sample within %d ms", FIRST_SAMPLE_WAIT_MS);
    return false;
}

void app_main(void)
{
    const bsp_imu_desc_t *desc = bsp_imu_get_desc();
    if (desc == NULL || !desc->present) {
        // 板上没有这个器件时, 不要调 open: 它会返回 ESP_ERR_NOT_SUPPORTED.
        ESP_LOGI(TAG, "no IMU on this board");
        return;
    }

    bsp_imu_handle_t imu = NULL;
    esp_err_t ret = bsp_imu_open(&imu);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }
    ESP_LOGI(TAG, "imu opened");

    if (!wait_first_sample(imu)) {
        (void)bsp_imu_close(imu);
        return;
    }

    uint32_t previous_ticks = 0;
    for (int i = 0; i < SAMPLE_COUNT; ++i) {
        bsp_imu_data_t data = {0};
        ret = bsp_imu_read(imu, &data);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "read failed: %s", esp_err_to_name(ret));
            break;
        }

        const float accel = vector_length(data.accel_mps2_x, data.accel_mps2_y, data.accel_mps2_z);
        const float gyro = vector_length(data.gyro_rads_x, data.gyro_rads_y, data.gyro_rads_z);

        ESP_LOGI(TAG, "sample %2d: |a|=%6.2f m/s2  |w|=%6.3f rad/s  temp=%5.2f C  ticks=%" PRIu32 "%s",
                 i, accel, gyro, data.temperature_c, data.timestamp_ticks,
                 (i > 0 && data.timestamp_ticks == previous_ticks) ? "  (same as previous!)" : "");
        previous_ticks = data.timestamp_ticks;

        vTaskDelay(pdMS_TO_TICKS(20));
    }

    // 静止平放时 |a| 应接近 9.8 m/s^2, |w| 接近 0. 上面打印的数值可以据此对照.
    ESP_LOGI(TAG, "done (expect |a|~9.8 m/s2 and |w| near 0 when the board rests flat)");

    (void)bsp_imu_close(imu);
}
