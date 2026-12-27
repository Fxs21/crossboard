#include "hal_clock.h"

#include <string.h>

#include "bsp_rtc.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "hal_clock";
static bsp_rtc_handle_t s_rtc;
static bool s_rtc_checked;

void hal_clock_init(void)
{
    if (s_rtc_checked) {
        return;
    }
    s_rtc_checked = true;

    const bsp_rtc_desc_t *desc = bsp_rtc_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no RTC on this board");
        return;
    }

    esp_err_t ret = bsp_rtc_open(&s_rtc);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RTC open failed: %s", esp_err_to_name(ret));
        s_rtc = NULL;
    }
}

void hal_clock_get_info(hal_clock_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (s_rtc == NULL) {
        out_info->millis = (uint16_t)(lv_tick_get() % 1000u);
        return;
    }

    bsp_rtc_time_t time;
    bool valid = false;
    if (bsp_rtc_get_time(s_rtc, &time, &valid) == ESP_OK && valid) {
        out_info->valid  = 1;
        out_info->year   = time.year;
        out_info->month  = time.month;
        out_info->day    = time.day;
        out_info->hour   = time.hour;
        out_info->minute = time.minute;
        out_info->second = time.second;
    }
    out_info->millis = (uint16_t)(lv_tick_get() % 1000u);
}
