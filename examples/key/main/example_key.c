// example: bsp_key —— 读用户按键的瞬时电平.
//
// 演示: 每 50 ms 采样一次, 电平变化时打印. 按下/松开板上的 BOOT 键就能看到.
//
// 这个 API 只承诺瞬时电平: 不做去抖, 不产生事件, 不区分长短按.
// 采样节奏完全由调用方决定 —— 需要去抖或事件时, 自己在这里加.

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_key";

#define POLL_MS 50
#define RUN_SECONDS 20

void app_main(void)
{
    const bsp_key_desc_t *desc = bsp_key_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no GPIO user key on this board");
        return;
    }

    bsp_key_handle_t key = NULL;
    esp_err_t ret = bsp_key_open(&key);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    ESP_LOGI(TAG, ">>> press and release the BOOT key (watching for %d s)", RUN_SECONDS);

    bool previous = false;
    (void)bsp_key_is_pressed(key, &previous);
    ESP_LOGI(TAG, "initial level: %s", previous ? "pressed" : "released");

    int presses = 0;
    const int samples = RUN_SECONDS * 1000 / POLL_MS;
    for (int i = 0; i < samples; ++i) {
        bool pressed = false;
        if (bsp_key_is_pressed(key, &pressed) != ESP_OK) {
            ESP_LOGE(TAG, "read failed");
            break;
        }
        if (pressed != previous) {
            ESP_LOGI(TAG, "%s", pressed ? ">>> pressed" : "<<< released");
            if (pressed) {
                presses++;
            }
            previous = pressed;
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }

    ESP_LOGI(TAG, "done: %d press(es) in %d s", presses, RUN_SECONDS);
    (void)bsp_key_close(key);
}
