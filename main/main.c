#include <stdint.h>

#include "app.h"
#include "bsp_backlight.h"
#include "bsp_display.h"
#include "bsp_ui.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/hal.h"
#include "hal_backlight_board.h"
#include "lvgl.h"

#define TAG "main"

#define WARMUP_FRAMES     5
#define FALLBACK_DELAY_MS     10
#define FALLBACK_DELAY_MAX_MS 1000

static void run_frames(bsp_ui_handle_t ui, int frames)
{
    for (int i = 0; i < frames; i++) {
        uint32_t delay_ms = FALLBACK_DELAY_MS;
        esp_err_t ret     = bsp_ui_process(ui, &delay_ms);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "process failed: %s", esp_err_to_name(ret));
            return;
        }
        if (delay_ms > FALLBACK_DELAY_MAX_MS) {
            delay_ms = FALLBACK_DELAY_MS;
        }
        if (delay_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }
}

void app_main(void)
{
    const bsp_display_desc_t *display_desc = bsp_display_get_desc();
    if (display_desc == NULL || !display_desc->present) {
        ESP_LOGI(TAG, "no display on this board");
        return;
    }

    bsp_ui_handle_t ui = NULL;
    esp_err_t ret      = bsp_ui_open(&ui);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ui open failed: %s", esp_err_to_name(ret));
        return;
    }

    lv_display_t *display = bsp_ui_get_lvgl_display(ui);
    lv_sysmon_hide_performance(display);
#if LV_USE_MEM_MONITOR
    lv_sysmon_hide_memory(display);
#endif

    lv_group_t *group = lv_group_get_default();
    if (group == NULL) {
        group = lv_group_create();
        if (group != NULL) {
            lv_group_set_default(group);
        }
    }

    hal_backlight_bind_ui(ui);
    hal_init();
    if (!app_init()) {
        ESP_LOGE(TAG, "app init failed");
        (void)bsp_ui_close(ui);
        return;
    }

    run_frames(ui, WARMUP_FRAMES);
    const bsp_backlight_desc_t *backlight_desc = bsp_backlight_get_desc();
    if (backlight_desc != NULL && backlight_desc->present) {
        ret = bsp_ui_set_backlight(ui, 100);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "backlight on failed: %s", esp_err_to_name(ret));
        }
    }

    ESP_LOGI(TAG, "entering xtrack loop");
    for (;;) {
        uint32_t delay_ms = FALLBACK_DELAY_MS;
        ret               = bsp_ui_process(ui, &delay_ms);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "process failed: %s", esp_err_to_name(ret));
            break;
        }
        if (delay_ms > FALLBACK_DELAY_MAX_MS) {
            delay_ms = FALLBACK_DELAY_MS;
        }
        if (delay_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }

    (void)bsp_ui_close(ui);
}
