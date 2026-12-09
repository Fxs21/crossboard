// example: bsp_camera —— 从摄像头取一帧.
//
// 演示: 连续取 10 帧, 打印每帧的尺寸、格式、字节数和时间戳.
//
// 关键约定:
//   - capture() 返回的帧缓冲归 BSP 所有, 直到调 release_frame() 或 close().
//   - 一帧没释放之前不允许再 capture (返回 ESP_ERR_INVALID_STATE).
//   - release_frame() 要求传回的 frame.data 与当前持有的缓冲一致,
//     所以不要自己改 frame 结构体再传回来.
//   - capture() 可能阻塞等待帧就绪, 取决于 grab_mode 配置.
//
// 这个 example 只验证取流, 不显示图像.
//
// 为什么拆开: "sensor 出不出数据" 和 "面板刷不刷得动" 是两个独立的失败点.
// 混在一起时黑屏, 你分不清是摄像头没出流, 还是显示通路断了. 这里把取流的
// 结论先用日志钉死, 图像通路的问题另外查.
//
// 想肉眼看画面的话, 临时在收帧那段加上显示: open 一次 bsp_display_open(),
// 把 frame.data 按 stride 逐行写进 bsp_display_write(), 每帧之间等传输完成
// 回调. 注意面板字节序是板级事实 (DoerS3 小端, AuraS3 high-byte-first),
// 写之前要按 bsp_board_get_info()->id 决定要不要 bswap.
//
// 只有 DoerS3 有摄像头, 且需要 CONFIG_BSP_ENABLE_CAMERA=y 才编进固件.

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include "bsp_camera.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_camera";

#define FRAME_COUNT 10
#define FRAME_INTERVAL_MS 200

// 统计非零字节比例: 全零的帧说明 sensor 出了流但内容是空的 (镜头盖/初始化失败).
static double non_zero_ratio(const uint8_t *data, size_t len)
{
    if (len == 0) {
        return 0.0;
    }
    size_t non_zero = 0;
    for (size_t i = 0; i < len; ++i) {
        if (data[i] != 0) {
            non_zero++;
        }
    }
    return (double)non_zero / (double)len;
}

void app_main(void)
{
    const bsp_camera_desc_t *desc = bsp_camera_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no camera on this board");
        ESP_LOGI(TAG, "hint: DoerS3 needs CONFIG_BSP_ENABLE_CAMERA=y to build the camera port");
        return;
    }
    ESP_LOGI(TAG, "camera: %ux%u format=%d",
             (unsigned)desc->width, (unsigned)desc->height, (int)desc->pixel_format);

    bsp_camera_handle_t camera = NULL;
    esp_err_t ret = bsp_camera_open(&camera);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    uint64_t previous_ts = 0;
    int captured = 0;
    int failures = 0;

    ESP_LOGI(TAG, ">>> capturing %d frames", FRAME_COUNT);
    for (int i = 0; i < FRAME_COUNT; ++i) {
        bsp_camera_frame_t frame = {0};
        ret = bsp_camera_capture(camera, &frame);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "frame %d: capture failed: %s", i, esp_err_to_name(ret));
            failures++;
            vTaskDelay(pdMS_TO_TICKS(FRAME_INTERVAL_MS));
            continue;
        }

        const double ratio = non_zero_ratio(frame.data, frame.len);
        const bool ts_advanced = (i == 0) || (frame.timestamp_us > previous_ts);
        ESP_LOGI(TAG, "frame %2d: %ux%u %u B stride=%" PRIu32 " non-zero=%.1f%% ts=%" PRIu64 " us%s",
                 i, (unsigned)frame.width, (unsigned)frame.height, (unsigned)frame.len,
                 frame.stride_bytes, ratio * 100.0, frame.timestamp_us,
                 ts_advanced ? "" : "  (timestamp did not advance!)");

        if (ratio < 0.01) {
            ESP_LOGW(TAG, "  frame is almost entirely zero; the sensor may not be producing real data");
        }

        previous_ts = frame.timestamp_us;
        captured++;

        // 必须释放, 否则下一次 capture 会被拒绝.
        ret = bsp_camera_release_frame(camera, &frame);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "release failed: %s", esp_err_to_name(ret));
            break;
        }

        vTaskDelay(pdMS_TO_TICKS(FRAME_INTERVAL_MS));
    }

    ESP_LOGI(TAG, "done: %d frame(s) captured, %d failure(s)", captured, failures);
    if (captured == 0) {
        ESP_LOGW(TAG, "no frame at all; check the camera module is seated and powered");
    }

    (void)bsp_camera_close(camera);
}
