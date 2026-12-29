// example: bsp_sdcard —— 挂载 SD 卡并读写文件.
//
// 演示:
//   1. 先 get_info() 看挂载前的状态 (mounted == false)
//   2. mount() 挂载到 /sdcard
//   3. get_info() / get_fs_info() 读卡片信息和剩余空间
//   4. 写一个文件再读回来比对
//   5. close() 会自动卸载 (不需要手动 unmount)
//
// mount_point 必须以 '/' 开头. close() 时如果还挂着, BSP 会自动 unmount.

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bsp_sdcard.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_sdcard";

#define MOUNT_POINT "/sdcard"
#define TEST_PATH MOUNT_POINT "/example_sdcard.bin"
#define TEST_BYTES 4096

static uint8_t s_write_buf[TEST_BYTES];
static uint8_t s_read_buf[TEST_BYTES];

static void print_card_info(bsp_sdcard_handle_t card)
{
    bsp_sdcard_info_t info = {0};
    if (bsp_sdcard_get_info(card, &info) == ESP_OK && info.mounted) {
        ESP_LOGI(TAG, "card: name=%s type=%d capacity=%.1f MB sectors=%" PRIu64
                      " sector_size=%u bus_width=%u real_freq=%d kHz",
                 info.name, (int)info.type,
                 (double)info.capacity_bytes / (1024.0 * 1024.0),
                 info.sector_count, (unsigned)info.sector_size,
                 (unsigned)info.bus_width, info.real_freq_khz);
    } else {
        ESP_LOGW(TAG, "card info: not mounted");
    }

    bsp_sdcard_fs_info_t fs = {0};
    if (bsp_sdcard_get_fs_info(card, &fs) == ESP_OK && fs.mounted) {
        ESP_LOGI(TAG, "fs: total=%.1f MB free=%.1f MB",
                 (double)fs.total_bytes / (1024.0 * 1024.0),
                 (double)fs.free_bytes / (1024.0 * 1024.0));
    }
}

void app_main(void)
{
    const bsp_sdcard_desc_t *desc = bsp_sdcard_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no sdcard on this board");
        return;
    }

    bsp_sdcard_handle_t card = NULL;
    esp_err_t ret = bsp_sdcard_open(&card);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    // ---- 1. 挂载前 ----
    // 未挂载时 get_info 仍然返回 OK, 但 mounted 为 false; 这是正常状态, 不是错误.
    bsp_sdcard_info_t before = {0};
    if (bsp_sdcard_get_info(card, &before) == ESP_OK) {
        ESP_LOGI(TAG, "before mount: mounted=%s", before.mounted ? "true" : "false");
    }

    // ---- 2. 挂载 ----
    ret = bsp_sdcard_mount(card, MOUNT_POINT);
    if (ret != ESP_OK) {
        // 没插卡时这里通常是 ESP_FAIL 或超时.
        ESP_LOGE(TAG, "mount failed: %s (is a card inserted?)", esp_err_to_name(ret));
        (void)bsp_sdcard_close(card);
        return;
    }
    const char *mp = NULL;
    if (bsp_sdcard_get_mount_point(card, &mp) == ESP_OK) {
        ESP_LOGI(TAG, "mounted at %s", mp);
    }
    print_card_info(card);

    // ---- 3. 写 ----
    for (size_t i = 0; i < sizeof(s_write_buf); ++i) {
        s_write_buf[i] = (uint8_t)(i & 0xFF);
    }
    const int64_t write_start = esp_timer_get_time();
    FILE *f = fopen(TEST_PATH, "wb");
    if (f == NULL) {
        ESP_LOGE(TAG, "fopen(wb) failed");
        (void)bsp_sdcard_close(card);
        return;
    }
    const size_t written = fwrite(s_write_buf, 1, sizeof(s_write_buf), f);
    const int write_close = fclose(f);
    const int64_t write_us = esp_timer_get_time() - write_start;
    ESP_LOGI(TAG, "wrote %u/%u bytes in %lld us (%.0f kB/s)",
             (unsigned)written, (unsigned)sizeof(s_write_buf), (long long)write_us,
             write_us > 0 ? (double)written * 1000000.0 / (double)write_us / 1024.0 : 0.0);
    if (written != sizeof(s_write_buf) || write_close != 0) {
        ESP_LOGE(TAG, "write failed: %u/%u bytes, fclose=%d",
                 (unsigned)written, (unsigned)sizeof(s_write_buf), write_close);
        (void)bsp_sdcard_close(card);
        return;
    }

    // ---- 4. 读回并比对 ----
    f = fopen(TEST_PATH, "rb");
    if (f == NULL) {
        ESP_LOGE(TAG, "fopen(rb) failed");
        (void)bsp_sdcard_close(card);
        return;
    }
    const size_t nread = fread(s_read_buf, 1, sizeof(s_read_buf), f);
    const int read_close = fclose(f);
    if (read_close != 0) {
        ESP_LOGE(TAG, "fclose(rb) failed");
        (void)bsp_sdcard_close(card);
        return;
    }

    const bool match = (nread == written) && (memcmp(s_write_buf, s_read_buf, nread) == 0);
    ESP_LOGI(TAG, "read back %u bytes, content %s", (unsigned)nread, match ? "MATCHES" : "DIFFERS");
    if (!match) {
        ESP_LOGW(TAG, "round trip failed; the card or the FAT layer may be unreliable");
    }

    // ---- 5. close 会自动卸载 ----
    ESP_LOGI(TAG, "closing (auto-unmount)");
    (void)bsp_sdcard_close(card);
    ESP_LOGI(TAG, "done");
}
