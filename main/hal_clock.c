/**
 * @file  hal_clock.c
 * @brief Board-side clock HAL backed by the external PCF85063 RTC
 *
 * The RTC Oscillator Stop (OS) flag is set on a first power-up or after the
 * backup domain has lost power. The README build-time fallback strategy is
 * used: a valid, sane RTC reading is authoritative; otherwise the RTC is seeded
 * from __DATE__/__TIME__ (which clears OS) and a software copy driven by the
 * monotonic microsecond timer keeps time if the RTC cannot be read or is still
 * invalid. A valid RTC read later re-anchors the software copy.
 */
#include "hal_clock.h"

#include <stdio.h>
#include <string.h>

#include "bsp_rtc.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "hal_clock";

static bsp_rtc_handle_t s_rtc;
static bool s_rtc_checked;

/* Base instant of the software clock: calendar seconds at a monotonic tick. */
static bool s_sw_valid;
static int64_t s_sw_base_us;
static int64_t s_sw_base_sec;
static int64_t s_last_rtc_sec;
static bool s_rtc_seen;

static bool is_leap_year(int year)
{
    return ((year % 4) == 0 && (year % 100) != 0) || ((year % 400) == 0);
}

static int days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return days[month - 1];
}

static bool time_is_sane(const bsp_rtc_time_t *t)
{
    return t->year >= 2024 && t->year <= 2099 && t->month >= 1 && t->month <= 12 && t->day >= 1 &&
           t->day <= days_in_month(t->year, t->month) && t->hour <= 23 && t->minute <= 59 &&
           t->second <= 59;
}

/* Days since 1970-01-01 (Howard Hinnant's civil calendar algorithms). */
static int64_t days_from_civil(int year, unsigned month, unsigned day)
{
    year -= month <= 2;
    const int64_t era  = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = (unsigned)(year - era * 400);
    const unsigned doy = (153u * (month + (month > 2 ? -3u : 9u)) + 2u) / 5u + day - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

static int64_t calendar_to_seconds(const bsp_rtc_time_t *t)
{
    const int64_t days = days_from_civil((int)t->year, t->month, t->day);
    return days * 86400 + (int64_t)t->hour * 3600 + (int64_t)t->minute * 60 + t->second;
}

static void seconds_to_calendar(int64_t seconds, int *year, unsigned *month, unsigned *day,
                                unsigned *hour, unsigned *minute, unsigned *second)
{
    int64_t days = seconds / 86400;
    seconds %= 86400;
    if (seconds < 0) {
        seconds += 86400;
        days -= 1;
    }
    days += 719468;
    const int64_t era  = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    const int y        = (int)yoe + (int)era * 400;
    const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const unsigned mp  = (5u * doy + 2u) / 153u;
    const unsigned d   = doy - (153u * mp + 2u) / 5u + 1u;
    const unsigned m   = mp + (mp < 10 ? 3u : (unsigned)-9);
    *year              = y + (m <= 2u);
    *month             = m;
    *day               = d;
    *hour              = (unsigned)(seconds / 3600);
    seconds %= 3600;
    *minute = (unsigned)(seconds / 60);
    *second = (unsigned)(seconds % 60);
}

static bool parse_build_time(bsp_rtc_time_t *out)
{
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char month_text[4]                = {0};
    int day                           = 0;
    int year                          = 0;
    int hour                          = 0;
    int minute                        = 0;
    int second                        = 0;
    if (sscanf(__DATE__, "%3s %d %d", month_text, &day, &year) != 3 ||
        sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second) != 3) {
        return false;
    }
    int month = 0;
    for (int i = 0; i < 12; ++i) {
        if (strcmp(month_text, months[i]) == 0) {
            month = i + 1;
            break;
        }
    }
    if (month == 0) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->year   = (uint16_t)year;
    out->month  = (uint8_t)month;
    out->day    = (uint8_t)day;
    out->hour   = (uint8_t)hour;
    out->minute = (uint8_t)minute;
    out->second = (uint8_t)second;
    return time_is_sane(out);
}

static bsp_rtc_time_t build_time(void)
{
    bsp_rtc_time_t t;
    if (!parse_build_time(&t)) {
        /* Fallback only if the compiler emits an unexpected date format. */
        memset(&t, 0, sizeof(t));
        t.year  = 2026;
        t.month = 1;
        t.day   = 1;
    }
    return t;
}

static void sw_anchor(const bsp_rtc_time_t *t)
{
    s_sw_base_sec = calendar_to_seconds(t);
    s_sw_base_us  = esp_timer_get_time();
    s_sw_valid    = true;
}

static bool read_sane_rtc(bsp_rtc_time_t *t)
{
    if (s_rtc == NULL) {
        return false;
    }
    bool valid = false;
    memset(t, 0, sizeof(*t));
    if (bsp_rtc_get_time(s_rtc, t, &valid) == ESP_OK && valid && time_is_sane(t)) {
        return true;
    }
    return false;
}

void hal_clock_init(void)
{
    if (s_rtc_checked) {
        return;
    }
    s_rtc_checked = true;

    const bsp_rtc_desc_t *desc = bsp_rtc_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no RTC on this board, using build-time software clock");
        bsp_rtc_time_t seed = build_time();
        sw_anchor(&seed);
        return;
    }

    esp_err_t ret = bsp_rtc_open(&s_rtc);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RTC open failed: %s, using build-time software clock", esp_err_to_name(ret));
        s_rtc               = NULL;
        bsp_rtc_time_t seed = build_time();
        sw_anchor(&seed);
        return;
    }

    bsp_rtc_time_t rtc_time;
    if (read_sane_rtc(&rtc_time)) {
        sw_anchor(&rtc_time);
        s_last_rtc_sec = calendar_to_seconds(&rtc_time);
        s_rtc_seen     = true;
        ESP_LOGI(TAG, "RTC valid: %04u-%02u-%02u %02u:%02u:%02u", (unsigned)rtc_time.year,
                 (unsigned)rtc_time.month, (unsigned)rtc_time.day, (unsigned)rtc_time.hour,
                 (unsigned)rtc_time.minute, (unsigned)rtc_time.second);
        return;
    }

    /* OS flag set (first boot / backup domain lost) or unreadable: seed the RTC
     * from firmware build time. bsp_rtc_set_time() clears OS and updates wday. */
    bsp_rtc_time_t seed = build_time();
    sw_anchor(&seed);
    ret = bsp_rtc_set_time(s_rtc, &seed);
    if (ret == ESP_OK) {
        ESP_LOGW(TAG,
                 "RTC invalid (OS set), initialised from build time: %04u-%02u-%02u "
                 "%02u:%02u:%02u",
                 (unsigned)seed.year, (unsigned)seed.month, (unsigned)seed.day, (unsigned)seed.hour,
                 (unsigned)seed.minute, (unsigned)seed.second);
    } else {
        ESP_LOGE(TAG, "RTC seed failed: %s, clock continues in software", esp_err_to_name(ret));
    }
}

void hal_clock_get_info(hal_clock_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    const int64_t now_us = esp_timer_get_time();
    bsp_rtc_time_t rtc_time;
    if (read_sane_rtc(&rtc_time)) {
        /* Re-anchor only when the hardware reading actually moved forward.
         * A stopped RTC returning the same sane value must not freeze the
         * software copy driven by esp_timer. */
        const int64_t rtc_sec = calendar_to_seconds(&rtc_time);
        if (!s_rtc_seen || rtc_sec != s_last_rtc_sec) {
            sw_anchor(&rtc_time);
            s_last_rtc_sec = rtc_sec;
            s_rtc_seen     = true;
        }
    }
    if (!s_sw_valid) {
        bsp_rtc_time_t seed = build_time();
        sw_anchor(&seed);
    }

    const int64_t elapsed = now_us - s_sw_base_us;
    const int64_t secs    = s_sw_base_sec + (elapsed >= 0 ? elapsed / 1000000 : 0);
    int year;
    unsigned month, day, hour, minute, second;
    seconds_to_calendar(secs, &year, &month, &day, &hour, &minute, &second);

    out_info->valid  = 1;
    out_info->year   = (uint16_t)year;
    out_info->month  = (uint8_t)month;
    out_info->day    = (uint8_t)day;
    out_info->hour   = (uint8_t)hour;
    out_info->minute = (uint8_t)minute;
    out_info->second = (uint8_t)second;
    out_info->millis = (uint16_t)(now_us / 1000 % 1000);
}
