// example: bsp_gnss —— 从 GNSS 模组读原始 NMEA 字节流.
//
// 演示: 连续读取 UART 字节, 按行切分并打印完整的 NMEA 语句.
//
// 注意: bsp_gnss_read() 只返回原始字节, 不解析定位结果. 解析 NMEA
// (如 $GNRMC / $GNGGA) 是应用层的事; 这里只把句子切出来打印.
//
// 只有 DoerS3 贴了 GNSS 模组; AuraS3 走 unsupported stub, present=false.

#include <inttypes.h>
#include <stdint.h>
#include <string.h>

#include "bsp_gnss.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_gnss";

#define READ_TIMEOUT_MS 2000
#define NMEA_LINE_MAX 128
#define RUN_SECONDS 20

// 把字节流按 '\n' 切成行; 行太长时丢弃, 避免越界.
static void feed_line(char *line, size_t *len, const uint8_t *data, size_t data_len, int *printed)
{
    for (size_t i = 0; i < data_len; ++i) {
        const char c = (char)data[i];
        if (c == '\n') {
            if (*len > 0) {
                line[*len] = '\0';
                // NMEA 句子以 $ 开头, 到 *cs 结束; 只打印这种完整行.
                if (line[0] == '$') {
                    ESP_LOGI(TAG, "nmea: %s", line);
                    (*printed)++;
                }
            }
            *len = 0;
        } else if (c != '\r') {
            if (*len < NMEA_LINE_MAX - 1) {
                line[(*len)++] = c;
            } else {
                *len = 0; // 超长行丢弃
            }
        }
    }
}

void app_main(void)
{
    const bsp_gnss_desc_t *desc = bsp_gnss_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no GNSS on this board");
        return;
    }

    bsp_gnss_handle_t gnss = NULL;
    esp_err_t ret = bsp_gnss_open(&gnss);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "open failed: %s", esp_err_to_name(ret));
        return;
    }

    ESP_LOGI(TAG, "reading NMEA for %d s (outdoors for a fix, indoors usually only GGA/GSA)", RUN_SECONDS);

    uint8_t buf[256];
    char line[NMEA_LINE_MAX] = {0};
    size_t line_len = 0;
    int printed = 0;
    int reads = 0;
    int timeouts = 0;

    const int iterations = RUN_SECONDS * 1000 / READ_TIMEOUT_MS;
    for (int i = 0; i < iterations; ++i) {
        size_t got = 0;
        ret = bsp_gnss_read(gnss, buf, sizeof(buf), &got, READ_TIMEOUT_MS);
        if (ret == ESP_ERR_TIMEOUT) {
            // 超时是正常的: 模组按固定周期发句子, 两次之间可能没有数据.
            timeouts++;
            continue;
        }
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "read failed: %s", esp_err_to_name(ret));
            break;
        }
        reads++;
        feed_line(line, &line_len, buf, got, &printed);
    }

    ESP_LOGI(TAG, "done: %d read(s), %d timeout(s), %d NMEA sentence(s) printed",
             reads, timeouts, printed);
    if (printed == 0) {
        ESP_LOGW(TAG, "no NMEA data. On DoerS3 check the module is seated; "
                      "AuraS3 has no module fitted.");
    }

    (void)bsp_gnss_close(gnss);
}
