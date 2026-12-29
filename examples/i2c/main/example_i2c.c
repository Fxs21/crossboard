// example: bsp_i2c —— 总线诊断.
//
// 演示三件事:
//   1. 用 bsp_i2c_scan() 枚举总线上的所有设备
//   2. 用 bsp_i2c_probe() 检查某个地址在不在
//   3. 用 bsp_i2c_acquire() 拿到原生 I2C 句柄, 接自己的从设备
//
// 这条总线是板级共享资源: BSP 的 IMU / 触摸 / 音频 / PMU / RTC 都挂在上面.
// 应用要接自己的 I2C 器件时, 必须通过 bsp_i2c_acquire() 拿同一条总线,
// 不要自己在相同引脚上再建一条 —— 引脚分配属于板级事实, 在 board port 里.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "bsp_board.h"
#include "bsp_i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_i2c";

// 扫描缓冲区: 覆盖整个可探测地址段 (0x03..0x77).
#define SCAN_CAPACITY (BSP_I2C_SCAN_LAST_ADDR - BSP_I2C_SCAN_FIRST_ADDR + 1)

static void print_scan_table(const uint8_t *addresses, size_t count)
{
    ESP_LOGI(TAG, "scan found %u device(s)", (unsigned)count);
    ESP_LOGI(TAG, "     00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f");
    for (uint8_t row = 0; row <= 0x70; row = (uint8_t)(row + 0x10)) {
        char line[80];
        int pos = snprintf(line, sizeof(line), "%02x:", row);
        for (uint8_t col = 0; col < 0x10; ++col) {
            const uint8_t addr = (uint8_t)(row + col);
            bool found = false;
            for (size_t i = 0; i < count; ++i) {
                if (addresses[i] == addr) {
                    found = true;
                    break;
                }
            }
            pos += snprintf(line + pos, sizeof(line) - (size_t)pos, found ? " %02x" : " --", addr);
        }
        ESP_LOGI(TAG, "%s", line);
    }
}

void app_main(void)
{
    const bsp_board_info_t *board = bsp_board_get_info();
    ESP_LOGI(TAG, "board: %s", board != NULL ? board->name : "unknown");

    // ---- 1. 扫描整条总线 ----
    // scan 会把探测到的地址写进缓冲区, 并通过 count_out 回报总数.
    // 缓冲区不够时不算错误, count_out 仍是完整数量, 调用方可据此决定是否扩容.
    // 这里容量覆盖整个 7-bit 地址段, 所以 count <= SCAN_CAPACITY 恒成立.
    uint8_t addresses[SCAN_CAPACITY];
    size_t count = 0;
    esp_err_t ret = bsp_i2c_scan(addresses, SCAN_CAPACITY, &count, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "scan failed: %s", esp_err_to_name(ret));
        return;
    }
    print_scan_table(addresses, count < SCAN_CAPACITY ? count : SCAN_CAPACITY);

    // ---- 2. 探测单个地址 ----
    // probe 用于确认某个具体器件在不在线; 地址超出 0x03..0x77 会被拒绝.
    // 返回值: ESP_OK = 在线, ESP_ERR_NOT_FOUND / ESP_ERR_TIMEOUT = 不在.
    static const struct {
        uint8_t address;
        const char *note;
    } probes[] = {
        {0x18, "audio codec (ES8311)"},
        {0x68, "typical RTC (PCF8563 style)"},
        {0x77, "last addressable slot"},
    };
    for (size_t i = 0; i < sizeof(probes) / sizeof(probes[0]); ++i) {
        const esp_err_t probe_ret = bsp_i2c_probe(probes[i].address, 0);
        ESP_LOGI(TAG, "probe 0x%02x (%-30s): %s",
                 probes[i].address, probes[i].note, esp_err_to_name(probe_ret));
    }

    // ---- 3. 拿原生句柄接自己的器件 ----
    // bsp_i2c_acquire() 是 public API 里唯一暴露原生类型的入口 (escape hatch).
    // 引用计数: 每次 acquire 都必须配对一次 release, 最后一次 release 才会拆总线.
    i2c_master_bus_handle_t bus = NULL;
    ret = bsp_i2c_acquire(&bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "acquire failed: %s", esp_err_to_name(ret));
        return;
    }
    ESP_LOGI(TAG, "acquired native bus handle: %p", (void *)bus);

    // 有了 bus 就能挂自己的从设备. 这里不真的挂, 只演示句柄可用:
    //    i2c_device_config_t cfg = {
    //        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
    //        .device_address = 0x50,
    //        .scl_speed_hz = 400000,
    //    };
    //    i2c_master_dev_handle_t dev = NULL;
    //    i2c_master_bus_add_device(bus, &cfg, &dev);
    //    ... 用 dev 读写 ...
    //    i2c_master_bus_rm_device(dev);

    ESP_LOGI(TAG, "releasing bus");
    ret = bsp_i2c_release();
    ESP_LOGI(TAG, "release: %s", esp_err_to_name(ret));

    // 再 release 一次会报 ESP_ERR_INVALID_STATE: 计数已经归零.
    ESP_LOGI(TAG, "release again: %s", esp_err_to_name(bsp_i2c_release()));

    ESP_LOGI(TAG, "done");
}
