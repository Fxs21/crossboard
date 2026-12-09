// example: bsp_rtc —— 读写实时时钟.
//
// 演示:
//   1. 读当前时间, 并检查 valid 标志 (芯片掉过电时时间不可信)
//   2. 写一个时间, 再读回来确认
//   3. 隔一秒再读, 确认走时
//
// valid_out 的含义: PCF85063 的 OS (Oscillator Stopped) 标志为 1 时说明
// 振荡器停过, 之前的走时不可靠. set_time() 会清掉这个标志.
//
// 只有 AuraS3 有 RTC; DoerS3 的 bsp_rtc_* 全部返回 ESP_ERR_NOT_SUPPORTED.

#include <stdint.h>

#include "bsp_rtc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_rtc";

static void print_time(const char *label, const bsp_rtc_time_t *t, bool valid)
{
    ESP_LOGI(TAG, "%s: %04u-%02u-%02u %02u:%02u:%02u (valid=%s)",
             label, (unsigned)t->year, (unsigned)t->month, (unsigned)t->day,
             (unsigned)t->hour, (unsigned)t->minute, (unsigned)t->second,
             valid ? "true" : "false (oscillator stopped, time is not trustworthy)");
}

void app_main(void)
{
    const bsp_rtc_desc_t *desc = bsp_rtc_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no RTC on this board");
        return;
    }

    bsp_rtc_handle_t rtc = NULL;
    esp_err_t ret = bsp_rtc_open(&rtc);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    // ---- 1. 读当前时间 ----
    bsp_rtc_time_t now = {0};
    bool valid = false;
    ret = bsp_rtc_get_time(rtc, &now, &valid);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "get_time failed: %s", esp_err_to_name(ret));
        (void)bsp_rtc_close(rtc);
        return;
    }
    print_time("current", &now, valid);

    // ---- 2. 写入一个时间, 再读回 ----
    // 字段范围: year 2000..2099, month 1..12, day 1..31, hour 0..23,
    // minute/second 0..59. 越界返回 ESP_ERR_INVALID_ARG 且不写芯片.
    const bsp_rtc_time_t target = {
        .year = 2026,
        .month = 12,
        .day = 4,
        .hour = 10,
        .minute = 30,
        .second = 0,
    };
    ret = bsp_rtc_set_time(rtc, &target);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "set_time failed: %s", esp_err_to_name(ret));
        (void)bsp_rtc_close(rtc);
        return;
    }
    ESP_LOGI(TAG, "set_time: %04u-%02u-%02u %02u:%02u:%02u",
             (unsigned)target.year, (unsigned)target.month, (unsigned)target.day,
             (unsigned)target.hour, (unsigned)target.minute, (unsigned)target.second);

    bsp_rtc_time_t readback = {0};
    bool readback_valid = false;
    if (bsp_rtc_get_time(rtc, &readback, &readback_valid) == ESP_OK) {
        print_time("read back", &readback, readback_valid);
        // 写入之后 OS 标志应该已经被清掉.
        if (!readback_valid) {
            ESP_LOGW(TAG, "valid is still false after set_time; check the OS flag handling");
        }
    }

    // ---- 3. 等两秒再读, 确认走时 ----
    ESP_LOGI(TAG, "waiting 2 s to check the clock advances...");
    vTaskDelay(pdMS_TO_TICKS(2000));

    bsp_rtc_time_t later = {0};
    bool later_valid = false;
    if (bsp_rtc_get_time(rtc, &later, &later_valid) == ESP_OK) {
        print_time("2 s later", &later, later_valid);
        const int delta = (int)later.second - (int)readback.second;
        ESP_LOGI(TAG, "seconds advanced by %d (expect 2)", delta);
    }

    (void)bsp_rtc_close(rtc);
    ESP_LOGI(TAG, "done");
}
