// example: bsp_ui —— 用 LVGL 做界面.
//
// 演示: 开一个 LVGL 屏, 跑 LVGL 官方的 widgets demo, 然后进主循环.
//
// 关键约定:
//   - bsp_ui_open() 内部会拿 display + touch + backlight, 所以它和直接
//     bsp_display_open() / bsp_touch_open() / bsp_backlight_open() 互斥.
//     同一个固件里只能选一种持有方式.
//   - open 之后背光是灭的 (驱动初始化占空比为 0), 要显式开. 这个顺序是
//     故意的: 应用可以先在暗屏下把首帧画好, 再亮屏, 避免看到初始化过程.
//   - 主循环每轮调 bsp_ui_process(), 它返回 LVGL 建议的延时 (ms), 不要自己
//     写死 sleep 时间.
//   - bsp_ui_get_lvgl_display() / bsp_ui_get_lvgl_indev() 是 BSP 有意暴露的
//     两个 escape hatch, 用来直接操作 LVGL 对象.

#include <stdint.h>

#include "bsp_backlight.h"
#include "bsp_display.h"
#include "bsp_ui.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lv_demos.h"
#include "lvgl.h"

static const char *TAG = "example_ui";

// bsp_ui_process() 万一返回 0 时的兜底延时, 避免主循环空转烧 CPU.
#define FALLBACK_DELAY_MS 10
// 亮屏前先刷的帧数: 让 demo 的首屏内容先落到面板.
#define WARMUP_FRAMES 5

// 跑 n 轮 LVGL, 每轮用 bsp_ui_process() 给出的延时.
static void run_frames(bsp_ui_handle_t ui, int frames)
{
    for (int i = 0; i < frames; ++i) {
        uint32_t delay_ms = FALLBACK_DELAY_MS;
        const esp_err_t ret = bsp_ui_process(ui, &delay_ms);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "process failed: %s", esp_err_to_name(ret));
            return;
        }
        if (delay_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }
}

void app_main(void)
{
    const bsp_display_desc_t *info = bsp_display_get_desc();
    if (info == NULL || !info->present) {
        ESP_LOGI(TAG, "no display on this board");
        return;
    }

    bsp_ui_handle_t ui = NULL;
    esp_err_t ret = bsp_ui_open(&ui);
    if (ret != ESP_OK) {
        // 常见原因: 另一个地方已经 open 了 display / touch / backlight.
        ESP_LOGE(TAG, "ui open failed: %s", esp_err_to_name(ret));
        return;
    }

    lv_display_t *display = bsp_ui_get_lvgl_display(ui);
    lv_indev_t *indev = bsp_ui_get_lvgl_indev(ui);
    ESP_LOGI(TAG, "lvgl display=%p indev=%p (%ux%u)",
             (void *)display, (void *)indev,
             (unsigned)info->width, (unsigned)info->height);

    // ---- 起官方 widgets demo ----
    // 它自己会接管当前屏幕, 不需要我们先建 container.
    // 同一份固件里换 demo 只需要换这一行 (以及 sdkconfig 里对应的开关):
    //   lv_demo_benchmark();   // 帧率基准
    //   lv_demo_stress();      // 压力测试
    ESP_LOGI(TAG, "starting lv_demo_widgets()");
    lv_demo_widgets();

    // ---- 点亮背光 ----
    // 先让 demo 的首屏内容刷到面板, 再亮屏.
    run_frames(ui, WARMUP_FRAMES);
    const bsp_backlight_desc_t *backlight = bsp_backlight_get_desc();
    if (backlight != NULL && backlight->present) {
        const esp_err_t bl_ret = bsp_ui_set_backlight(ui, 100);
        ESP_LOGI(TAG, "backlight on: %s", esp_err_to_name(bl_ret));
    } else {
        ESP_LOGI(TAG, "no backlight on this board");
    }

    // ---- 主循环 ----
    ESP_LOGI(TAG, "entering the ui loop; drag a slider or switch a tab");
    for (;;) {
        uint32_t delay_ms = FALLBACK_DELAY_MS;
        const esp_err_t proc_ret = bsp_ui_process(ui, &delay_ms);
        if (proc_ret != ESP_OK) {
            ESP_LOGE(TAG, "process failed: %s", esp_err_to_name(proc_ret));
            break;
        }
        if (delay_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }

    (void)bsp_ui_close(ui);
}
