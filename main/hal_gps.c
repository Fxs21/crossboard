#include "hal_gps.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bsp_gnss.h"
#include "esp_log.h"
#include "nmea_parser.h"
#include "hal_thread.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "hal_gps"

#define GNSS_READ_TIMEOUT_MS 1000
#define GNSS_STALE_MS        5000
#define GNSS_LOG_PERIOD_MS   5000
#define GNSS_READER_STACK    4096

static bsp_gnss_handle_t s_gnss;
static nmea_parser_t s_parser;
static hal_gps_info_t s_fix;
static uint32_t s_last_rx_ms;
static bool s_has_fix;
static portMUX_TYPE s_fix_lock = portMUX_INITIALIZER_UNLOCKED;

static uint32_t now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void publish_fix(const hal_gps_info_t *fix)
{
    taskENTER_CRITICAL(&s_fix_lock);
    s_fix = *fix;
    taskEXIT_CRITICAL(&s_fix_lock);
}

static void gnss_reader_task(void *arg)
{
    (void)arg;
    uint8_t buffer[256];
    uint32_t last_update_count = 0;
    uint32_t last_log_ms       = 0;
    bool was_valid             = false;
    bool warned_no_data        = false;
    uint32_t last_bytes_ms     = now_ms();

    for (;;) {
        size_t length = 0;
        esp_err_t ret =
            bsp_gnss_read(s_gnss, buffer, sizeof(buffer), &length, GNSS_READ_TIMEOUT_MS);
        if (ret != ESP_OK || length == 0) {
            if (!warned_no_data && (now_ms() - last_bytes_ms) >= GNSS_STALE_MS) {
                warned_no_data = true;
                ESP_LOGW(TAG, "no NMEA data for %d ms", (int)GNSS_STALE_MS);
            }
            continue;
        }
        warned_no_data = false;
        last_bytes_ms  = now_ms();

        nmea_parser_feed(&s_parser, buffer, length);
        if (s_parser.update_count == last_update_count) {
            continue;
        }
        last_update_count = s_parser.update_count;

        const hal_gps_info_t *fix = nmea_parser_get_fix(&s_parser);
        if (fix == NULL) {
            continue;
        }

        s_last_rx_ms = now_ms();
        s_has_fix    = true;
        publish_fix(fix);

        const bool valid = fix->is_valid != 0 && fix->satellites >= 3;
        if (valid != was_valid) {
            was_valid = valid;
            if (valid) {
                ESP_LOGI(TAG, "fix acquired: lat=%.6f lon=%.6f sat=%d speed=%.1f alt=%.1f",
                         fix->latitude, fix->longitude, (int)fix->satellites, (double)fix->speed,
                         (double)fix->altitude);
            } else {
                ESP_LOGI(TAG, "fix lost: sat=%d raw_valid=%d", (int)fix->satellites,
                         (int)fix->is_valid);
            }
        }
        if ((now_ms() - last_log_ms) >= GNSS_LOG_PERIOD_MS) {
            last_log_ms = now_ms();
            if (valid) {
                ESP_LOGI(TAG, "fix: lat=%.6f lon=%.6f sat=%d speed=%.1f course=%.1f alt=%.1f",
                         fix->latitude, fix->longitude, (int)fix->satellites, (double)fix->speed,
                         (double)fix->course, (double)fix->altitude);
            } else {
                ESP_LOGI(TAG, "no fix: sat=%d raw_valid=%d sentences=%lu updates=%lu bad_cksum=%lu",
                         (int)fix->satellites, (int)fix->is_valid,
                         (unsigned long)s_parser.sentence_count,
                         (unsigned long)s_parser.update_count,
                         (unsigned long)s_parser.checksum_error_count);
            }
        }
    }
}

void hal_gps_init(void)
{
    nmea_parser_init(&s_parser);
    memset(&s_fix, 0, sizeof(s_fix));
    s_has_fix    = false;
    s_last_rx_ms = 0;

    const bsp_gnss_desc_t *desc = bsp_gnss_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no GNSS on this board");
        return;
    }

    esp_err_t ret = bsp_gnss_open(&s_gnss);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GNSS open failed: %s", esp_err_to_name(ret));
        s_gnss = NULL;
        return;
    }

    if (hal_thread_start(gnss_reader_task, NULL, "gnss", GNSS_READER_STACK) == NULL) {
        ESP_LOGE(TAG, "GNSS reader task start failed");
        (void)bsp_gnss_close(s_gnss);
        s_gnss = NULL;
        return;
    }
    ESP_LOGI(TAG, "GNSS opened, reader task started");
}

void hal_gps_get_info(hal_gps_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (s_gnss == NULL || !s_has_fix) {
        return;
    }

    hal_gps_info_t fix;
    taskENTER_CRITICAL(&s_fix_lock);
    fix = s_fix;
    taskEXIT_CRITICAL(&s_fix_lock);

    if ((now_ms() - s_last_rx_ms) > GNSS_STALE_MS) {
        return;
    }
    *out_info = fix;
}
