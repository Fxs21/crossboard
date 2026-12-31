/**
 * @file  system_infos_page.c
 * @brief SystemInfos page -- fixed icon-ring presenter
 *
 * One static screen shows eight icon buttons on an outer ring and the selected
 * subsystem in the centre. Model subscriptions and the 1 Hz data pull are
 * unchanged; this file maps the model fields into one structured data struct
 * per subsystem and owns selection:
 *
 *   tap an icon              -> select that subsystem (Battery by default)
 *   swipe left / right       -> next / previous subsystem (wraps)
 *   swipe up                 -> back to Dialplate
 *   single tap in the centre -> nothing
 */
#include "system_infos_page.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "log.h"
#include "page_manager/page_manager.h"
#include "time_format.h"

#define TAG        "system_infos"
#define UPDATE_MS  20
#define PULL_MS    1000
#define VALUE_SIZE SYSTEM_INFOS_TEXT_MAX

#define XTRACK_STRINGIFY_(x) #x
#define XTRACK_STRINGIFY(x)  XTRACK_STRINGIFY_(x)

#if defined(__clang__)
#define COMPILER_NAME "Clang"
#define COMPILER_VERSION                                        \
    "v" XTRACK_STRINGIFY(__clang_major__) "." XTRACK_STRINGIFY( \
        __clang_minor__) "." XTRACK_STRINGIFY(__clang_patchlevel__)
#elif defined(__GNUC__)
#define COMPILER_NAME "GCC"
#define COMPILER_VERSION                                                                      \
    "v" XTRACK_STRINGIFY(__GNUC__) "." XTRACK_STRINGIFY(__GNUC_MINOR__) "." XTRACK_STRINGIFY( \
        __GNUC_PATCHLEVEL__)
#else
#define COMPILER_NAME    "Unknown"
#define COMPILER_VERSION "N/A"
#endif

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

static void format_voltage(int32_t millivolts, char *out, size_t out_size)
{
    if (millivolts < 0) {
        snprintf(out, out_size, "N/A");
        return;
    }
    snprintf(out, out_size, "%.2f V", (double)millivolts / 1000.0);
}

static void format_bytes(uint64_t bytes, char *out, size_t out_size)
{
    if (bytes >= 1024ULL * 1024ULL * 1024ULL) {
        snprintf(out, out_size, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ULL * 1024ULL) {
        snprintf(out, out_size, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        snprintf(out, out_size, "%.1f KB", (double)bytes / 1024.0);
    } else {
        snprintf(out, out_size, "%llu B", (unsigned long long)bytes);
    }
}

static const char *power_state_text(const hal_power_info_t *p)
{
    if (!p->valid) {
        return "N/A";
    }
    if (!p->battery_present) {
        return "NO BATTERY";
    }
    switch (p->power_state) {
    case HAL_POWER_STATE_STANDBY:
        return "STANDBY";
    case HAL_POWER_STATE_CHARGING:
        return "CHARGING";
    case HAL_POWER_STATE_DISCHARGING:
        return "DISCHARGING";
    default:
        return "N/A";
    }
}

static const char *charge_state_text(const hal_power_info_t *p)
{
    if (!p->valid || !p->battery_present) {
        return "N/A";
    }
    switch (p->charge_state) {
    case HAL_POWER_CHARGE_TRICKLE:
        return "TRICKLE";
    case HAL_POWER_CHARGE_PRECHARGE:
        return "PRECHARGE";
    case HAL_POWER_CHARGE_CC:
        return "CC";
    case HAL_POWER_CHARGE_CV:
        return "CV";
    case HAL_POWER_CHARGE_DONE:
        return "DONE";
    case HAL_POWER_CHARGE_NOT_CHARGING:
        return "NOT CHARGING";
    default:
        return "N/A";
    }
}

static const char *storage_type_text(hal_storage_type_t type)
{
    switch (type) {
    case HAL_STORAGE_TYPE_SDSC:
        return "SDSC";
    case HAL_STORAGE_TYPE_SDHC:
        return "SDHC";
    case HAL_STORAGE_TYPE_SDXC:
        return "SDXC";
    case HAL_STORAGE_TYPE_MMC:
        return "MMC";
    case HAL_STORAGE_TYPE_SDIO:
        return "SDIO";
    case HAL_STORAGE_TYPE_HOST:
        return "HOST";
    default:
        return "N/A";
    }
}

static const char *storage_fs_text(hal_storage_fs_t fs)
{
    switch (fs) {
    case HAL_STORAGE_FS_FATFS:
        return "FATFS";
    case HAL_STORAGE_FS_HOST:
        return "HOST";
    default:
        return "N/A";
    }
}

static void data_reset(system_infos_page_data_t *d, const char *title,
                       system_infos_hero_kind_t kind)
{
    memset(d, 0, sizeof(*d));
    d->title     = title;
    d->hero_kind = kind;
}

static void set_row(system_infos_page_data_t *d, int row, const char *label, const char *value)
{
    if (row < 0 || row >= SYSTEM_INFOS_ROW_COUNT) {
        return;
    }
    d->labels[row] = label;
    snprintf(d->values[row], VALUE_SIZE, "%s", value != NULL ? value : "N/A");
}

/* ------------------------------------------------------------------ */
/* Page content                                                        */
/* ------------------------------------------------------------------ */

static void fill_battery(system_infos_page_data_t *d, const hal_power_info_t *p)
{
    data_reset(d, "BATTERY", SYSTEM_INFOS_HERO_RING);
    const bool has_percent = p->valid && p->battery_present && p->percent >= 0 && p->percent <= 100;
    d->ring_valid          = has_percent;
    d->ring_value          = has_percent ? (int32_t)p->percent : 0;
    if (has_percent) {
        snprintf(d->hero_value, sizeof(d->hero_value), "%d", (int)p->percent);
        snprintf(d->hero_unit, sizeof(d->hero_unit), "%%");
    } else {
        snprintf(d->hero_value, sizeof(d->hero_value), "--");
        d->hero_unit[0] = '\0';
    }
    snprintf(d->hero_caption, sizeof(d->hero_caption), "%s",
             p->valid ? (p->battery_present ? power_state_text(p) : "NO BATTERY") : "N/A");

    set_row(d, 0, "POWER", power_state_text(p));
    set_row(d, 1, "STAGE", charge_state_text(p));
    char buf[24];
    if (p->valid && p->battery_present) {
        format_voltage(p->voltage_mv, buf, sizeof(buf));
    } else {
        snprintf(buf, sizeof(buf), "N/A");
    }
    set_row(d, 2, "VOLTAGE", buf);
    if (p->usb_present) {
        format_voltage(p->vbus_voltage_mv, buf, sizeof(buf));
    } else {
        snprintf(buf, sizeof(buf), "NONE");
    }
    set_row(d, 3, "USB", buf);
    if (p->valid) {
        format_voltage(p->system_voltage_mv, buf, sizeof(buf));
    } else {
        snprintf(buf, sizeof(buf), "N/A");
    }
    set_row(d, 4, "SYSTEM", buf);
    if (p->valid && p->pmu_temp_valid) {
        const int32_t t     = p->pmu_temp_c_x10;
        const int32_t abs_t = t < 0 ? -t : t;
        snprintf(buf, sizeof(buf), "%s%d.%d C", t < 0 ? "-" : "", (int)(abs_t / 10),
                 (int)(abs_t % 10));
    } else {
        snprintf(buf, sizeof(buf), "N/A");
    }
    set_row(d, 5, "PMU TEMP", buf);
}

static void fill_rtc(system_infos_page_data_t *d, const hal_clock_info_t *c)
{
    data_reset(d, "RTC", SYSTEM_INFOS_HERO_CLOCK);
    if (c->valid) {
        snprintf(d->clock_time, sizeof(d->clock_time), "%02u:%02u:%02u", (unsigned)c->hour,
                 (unsigned)c->minute, (unsigned)c->second);
        /* Sakamoto weekday from the calendar date (0 = Sunday). */
        int y   = (int)c->year;
        int m   = (int)c->month;
        int day = (int)c->day;
        if (m < 3) {
            m += 12;
            y -= 1;
        }
        const int wday = (day + (13 * (m + 1)) / 5 + y + y / 4 - y / 100 + y / 400) % 7;
        static const int wday_map[7] = {6, 0, 1, 2, 3, 4, 5};
        const int sunday0            = (wday_map[((wday % 7) + 7) % 7]);
        snprintf(d->clock_date, sizeof(d->clock_date), "%s  %04u-%02u-%02u", s_weekday[sunday0],
                 (unsigned)c->year, (unsigned)c->month, (unsigned)c->day);
        d->clock_second = c->second;
        char buf[16];
        snprintf(buf, sizeof(buf), "%04u", (unsigned)c->year);
        set_row(d, 0, "YEAR", buf);
        snprintf(buf, sizeof(buf), "%02u", (unsigned)c->month);
        set_row(d, 1, "MONTH", buf);
        snprintf(buf, sizeof(buf), "%02u", (unsigned)c->day);
        set_row(d, 2, "DAY", buf);
    } else {
        snprintf(d->clock_time, sizeof(d->clock_time), "--:--:--");
        snprintf(d->clock_date, sizeof(d->clock_date), "--- -- ---");
        d->clock_second = 0;
        set_row(d, 0, "YEAR", "N/A");
        set_row(d, 1, "MONTH", "N/A");
        set_row(d, 2, "DAY", "N/A");
    }
}

static void fill_storage(system_infos_page_data_t *d, const hal_storage_info_t *s)
{
    data_reset(d, "STORAGE", SYSTEM_INFOS_HERO_RING);
    const bool has_capacity = s->mounted && s->total_bytes > 0 && s->free_bytes <= s->total_bytes;
    int32_t free_pct        = 0;
    if (has_capacity) {
        free_pct = (int32_t)((s->free_bytes * 100ULL + s->total_bytes / 2) / s->total_bytes);
    }
    d->ring_valid = has_capacity;
    /* The gauge and the large number both mean FREE space: a nearly full ring
     * with "872.3 GB / FREE" reads as plenty of room left. */
    d->ring_value = free_pct;
    if (s->mounted) {
        char unit_text[16] = "";
        if (s->free_bytes >= 1024ULL * 1024ULL * 1024ULL) {
            snprintf(d->hero_value, sizeof(d->hero_value), "%.1f",
                     (double)s->free_bytes / (1024.0 * 1024.0 * 1024.0));
            snprintf(unit_text, sizeof(unit_text), "GB FREE");
        } else if (s->free_bytes >= 1024ULL * 1024ULL) {
            snprintf(d->hero_value, sizeof(d->hero_value), "%.1f",
                     (double)s->free_bytes / (1024.0 * 1024.0));
            snprintf(unit_text, sizeof(unit_text), "MB FREE");
        } else {
            snprintf(d->hero_value, sizeof(d->hero_value), "%.1f", (double)s->free_bytes / 1024.0);
            snprintf(unit_text, sizeof(unit_text), "KB FREE");
        }
        snprintf(d->hero_unit, sizeof(d->hero_unit), "%s", unit_text);
        snprintf(d->hero_caption, sizeof(d->hero_caption), "%s",
                 has_capacity ? "AVAILABLE" : "CAPACITY N/A");
    } else {
        snprintf(d->hero_value, sizeof(d->hero_value), "--");
        d->hero_unit[0] = '\0';
        snprintf(d->hero_caption, sizeof(d->hero_caption), "NOT MOUNTED");
    }

    set_row(d, 0, "STATUS", s->mounted ? "OK" : "N/A");
    char total_text[24], free_text[24];
    format_bytes(s->total_bytes, total_text, sizeof(total_text));
    format_bytes(s->free_bytes, free_text, sizeof(free_text));
    set_row(d, 1, "SIZE", s->mounted ? total_text : "N/A");
    set_row(d, 2, "FREE", s->mounted ? free_text : "N/A");
    set_row(d, 3, "TYPE", s->mounted ? storage_type_text(s->type) : "N/A");
    set_row(d, 4, "FS", s->mounted ? storage_fs_text(s->fs_type) : "N/A");
}

static void fill_system(system_infos_page_data_t *d)
{
    data_reset(d, "SYSTEM", SYSTEM_INFOS_HERO_TEXT);
    snprintf(d->hero_value, sizeof(d->hero_value), "X-TRACK");
    snprintf(d->hero_caption, sizeof(d->hero_caption), "crossboard  v2.7");

    char uptime[24];
    time_format_duration_ms((uint64_t)lv_tick_get(), uptime, sizeof(uptime));
    set_row(d, 0, "UPTIME", uptime);
    char buf[32];
    snprintf(buf, sizeof(buf), "v%u.%u.%u", (unsigned)LVGL_VERSION_MAJOR,
             (unsigned)LVGL_VERSION_MINOR, (unsigned)LVGL_VERSION_PATCH);
    set_row(d, 1, "LVGL", buf);
    snprintf(buf, sizeof(buf), "%s %s", COMPILER_NAME, COMPILER_VERSION);
    set_row(d, 2, "COMPILER", buf);
    set_row(d, 3, "BUILD DATE", __DATE__);
    set_row(d, 4, "BUILD TIME", __TIME__);
}

static void fill_gps(system_infos_page_data_t *d, const hal_gps_info_t *g)
{
    data_reset(d, "GPS", SYSTEM_INFOS_HERO_NUMBER);
    if (g->is_valid) {
        snprintf(d->hero_value, sizeof(d->hero_value), "%.1f", (double)g->speed);
        snprintf(d->hero_unit, sizeof(d->hero_unit), "km/h");
        snprintf(d->hero_caption, sizeof(d->hero_caption), "FIX  %d SAT", (int)g->satellites);
    } else {
        snprintf(d->hero_value, sizeof(d->hero_value), "--");
        snprintf(d->hero_caption, sizeof(d->hero_caption), "NO FIX");
    }

    char buf[VALUE_SIZE];
    if (g->is_valid) {
        snprintf(buf, sizeof(buf), "%.6f", g->latitude);
        set_row(d, 0, "LATITUDE", buf);
        snprintf(buf, sizeof(buf), "%.6f", g->longitude);
        set_row(d, 1, "LONGITUDE", buf);
        snprintf(buf, sizeof(buf), "%.1f m", (double)g->altitude);
        set_row(d, 2, "ALTITUDE", buf);
        snprintf(buf, sizeof(buf), "%.1f deg", (double)g->course);
        set_row(d, 3, "COURSE", buf);
        set_row(d, 4, "UTC", "N/A");
    } else {
        set_row(d, 0, "LATITUDE", "N/A");
        set_row(d, 1, "LONGITUDE", "N/A");
        set_row(d, 2, "ALTITUDE", "N/A");
        set_row(d, 3, "COURSE", "N/A");
        set_row(d, 4, "UTC", "N/A");
    }
}

static void fill_mag(system_infos_page_data_t *d, const hal_mag_info_t *m)
{
    data_reset(d, "MAG", SYSTEM_INFOS_HERO_COMPASS);
    d->compass_valid = m->valid;
    d->compass_deg   = m->heading_deg;
    if (m->valid) {
        snprintf(d->hero_value, sizeof(d->hero_value), "%.0f", (double)m->heading_deg);
        snprintf(d->hero_caption, sizeof(d->hero_caption), "HEADING");
    } else {
        snprintf(d->hero_value, sizeof(d->hero_value), "--");
        snprintf(d->hero_caption, sizeof(d->hero_caption), "NO DATA");
    }
    char buf[16];
    if (m->valid) {
        snprintf(buf, sizeof(buf), "%d", (int)m->x);
        set_row(d, 0, "X", buf);
        snprintf(buf, sizeof(buf), "%d", (int)m->y);
        set_row(d, 1, "Y", buf);
        snprintf(buf, sizeof(buf), "%d", (int)m->z);
        set_row(d, 2, "Z", buf);
    } else {
        set_row(d, 0, "X", "N/A");
        set_row(d, 1, "Y", "N/A");
        set_row(d, 2, "Z", "N/A");
    }
}

static void fill_imu(system_infos_page_data_t *d, const hal_imu_info_t *im)
{
    data_reset(d, "IMU", SYSTEM_INFOS_HERO_ATTITUDE);
    d->attitude_valid = im->valid;
    d->att_x          = im->accel_mps2_x;
    d->att_y          = im->accel_mps2_y;
    d->att_z          = im->accel_mps2_z;
    if (im->valid) {
        const float g =
            sqrtf(im->accel_mps2_x * im->accel_mps2_x + im->accel_mps2_y * im->accel_mps2_y +
                  im->accel_mps2_z * im->accel_mps2_z);
        snprintf(d->hero_caption, sizeof(d->hero_caption), "%.2f m/s2", (double)g);
    } else {
        snprintf(d->hero_caption, sizeof(d->hero_caption), "NO DATA");
    }

    char buf[16];
    if (im->valid) {
        snprintf(buf, sizeof(buf), "%.2f", (double)im->accel_mps2_x);
        set_row(d, 0, "Ax", buf);
        snprintf(buf, sizeof(buf), "%.2f", (double)im->accel_mps2_y);
        set_row(d, 1, "Ay", buf);
        snprintf(buf, sizeof(buf), "%.2f", (double)im->accel_mps2_z);
        set_row(d, 2, "Az", buf);
        snprintf(buf, sizeof(buf), "%.2f", (double)im->gyro_rads_x);
        set_row(d, 3, "Gx", buf);
        snprintf(buf, sizeof(buf), "%.2f", (double)im->gyro_rads_y);
        set_row(d, 4, "Gy", buf);
        snprintf(buf, sizeof(buf), "%.2f", (double)im->gyro_rads_z);
        set_row(d, 5, "Gz", buf);
    } else {
        set_row(d, 0, "Ax", "N/A");
        set_row(d, 1, "Ay", "N/A");
        set_row(d, 2, "Az", "N/A");
        set_row(d, 3, "Gx", "N/A");
        set_row(d, 4, "Gy", "N/A");
        set_row(d, 5, "Gz", "N/A");
    }
}

static void fill_sport(system_infos_page_data_t *d, const sport_status_t *s)
{
    data_reset(d, "SPORT", SYSTEM_INFOS_HERO_NUMBER);
    snprintf(d->hero_value, sizeof(d->hero_value), "%.2f", (double)(s->total_distance_m / 1000.0f));
    snprintf(d->hero_unit, sizeof(d->hero_unit), "km");
    snprintf(d->hero_caption, sizeof(d->hero_caption), "TOTAL DISTANCE");

    char time_text[24];
    time_format_duration_ms(s->total_time_ms, time_text, sizeof(time_text));
    set_row(d, 0, "TOTAL TIME", time_text);
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1f km/h", (double)s->max_speed_kph);
    set_row(d, 1, "MAX SPEED", buf);
    snprintf(buf, sizeof(buf), "%.1f km/h", (double)s->avg_speed_kph);
    set_row(d, 2, "AVG SPEED", buf);
}

static void fill_current_page(page_system_infos_t *page)
{
    system_infos_page_data_t *d   = &page->data;
    const system_infos_model_t *m = &page->model;
    switch (page->view.page) {
    case SYSTEM_INFOS_PAGE_RTC:
        fill_rtc(d, &m->clock_info);
        break;
    case SYSTEM_INFOS_PAGE_STORAGE:
        fill_storage(d, &m->storage_info);
        break;
    case SYSTEM_INFOS_PAGE_SYSTEM:
        fill_system(d);
        break;
    case SYSTEM_INFOS_PAGE_GPS:
        fill_gps(d, &m->gps_info);
        break;
    case SYSTEM_INFOS_PAGE_MAG:
        fill_mag(d, &m->mag_info);
        break;
    case SYSTEM_INFOS_PAGE_IMU:
        fill_imu(d, &m->imu_info);
        break;
    case SYSTEM_INFOS_PAGE_SPORT:
        fill_sport(d, &m->sport_status);
        break;
    case SYSTEM_INFOS_PAGE_BATTERY:
    default:
        fill_battery(d, &m->power_info);
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Events                                                              */
/* ------------------------------------------------------------------ */

static void show_page(page_system_infos_t *page, int index)
{
    index %= SYSTEM_INFOS_PAGE_COUNT;
    if (index < 0) {
        index += SYSTEM_INFOS_PAGE_COUNT;
    }
    /* Ignore new selection requests while the ring is rotating; the view also
     * guards this, but keeping the presenter's cached data in sync avoids
     * building data for a page that will not be shown yet. */
    if (system_infos_view_is_animating(&page->view)) {
        return;
    }
    page->view.page = index;
    fill_current_page(page);
    system_infos_view_set_page(&page->view, page->view.page, &page->data);
}

static void on_view_gesture(void *user_ctx, system_infos_gesture_t gesture)
{
    page_system_infos_t *page = user_ctx;
    if (page == NULL) {
        return;
    }
    switch (gesture) {
    case SYSTEM_INFOS_GESTURE_NEXT:
        show_page(page, page->view.page + 1);
        LOG_I(TAG, "SystemInfos swipe left -> %d (%s)", page->view.page, page->data.title);
        break;
    case SYSTEM_INFOS_GESTURE_PREV:
        show_page(page, page->view.page - 1);
        LOG_I(TAG, "SystemInfos swipe right -> %d (%s)", page->view.page, page->data.title);
        break;
    case SYSTEM_INFOS_GESTURE_BACK:
        LOG_I(TAG, "SystemInfos swipe up -> Dialplate");
        pm_pop(page->base.manager);
        break;
    default:
        break;
    }
}

static void on_view_icon(void *user_ctx, int index)
{
    page_system_infos_t *page = user_ctx;
    if (page == NULL || index < 0 || index >= SYSTEM_INFOS_PAGE_COUNT) {
        return;
    }
    if (index == page->view.page) {
        /* Re-tapping the already selected icon keeps the centre panel as is. */
        return;
    }
    show_page(page, index);
    LOG_I(TAG, "SystemInfos icon tap -> %d (%s)", page->view.page, page->data.title);
}

static void on_timer(lv_timer_t *timer)
{
    page_system_infos_t *page = lv_timer_get_user_data(timer);
    const uint32_t now        = lv_tick_get();
    if (page->last_pull_tick == 0 || (uint32_t)(now - page->last_pull_tick) >= PULL_MS) {
        page->last_pull_tick = now;
        system_infos_model_pull(&page->model);
        fill_current_page(page);
        system_infos_view_update(&page->view, &page->data);
    }
    system_infos_view_tick(&page->view, now);
}

static void on_load(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    system_infos_view_create(&page->view, base->root, on_view_gesture, on_view_icon, page);
    system_infos_model_init(&page->model, g_data_center);
    system_infos_model_pull(&page->model);
    page->view.page = SYSTEM_INFOS_PAGE_BATTERY;
    fill_current_page(page);
    system_infos_view_set_page(&page->view, page->view.page, &page->data);
    page->last_pull_tick = lv_tick_get();
}

static void on_will_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    system_infos_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_TRANSP);
    lv_obj_clear_flag(base->root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(base->root, LV_OPA_COVER, 0);
    system_infos_model_pull(&page->model);
    fill_current_page(page);
    system_infos_view_update(&page->view, &page->data);
    page->last_pull_tick = lv_tick_get();
}

static void on_did_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    page->timer               = lv_timer_create(on_timer, UPDATE_MS, page);
    if (page->timer != NULL) {
        lv_timer_ready(page->timer);
    }
    LOG_I(TAG, "SystemInfos page appeared (%s)", page->data.title);
}

static void on_will_disappear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
}

static void on_did_disappear(page_t *base)
{
    (void)base;
}

static void on_did_unload(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
    system_infos_model_deinit(&page->model);
    system_infos_view_delete(&page->view);
}

void page_system_infos_init(page_system_infos_t *page)
{
    memset(page, 0, sizeof(*page));
    page_vtable_t vtable = {
        .on_load           = on_load,
        .on_will_appear    = on_will_appear,
        .on_did_appear     = on_did_appear,
        .on_will_disappear = on_will_disappear,
        .on_did_disappear  = on_did_disappear,
        .on_did_unload     = on_did_unload,
    };
    page_init(&page->base, "SystemInfos", vtable);
    page_set_custom_anim(&page->base, LOAD_ANIM_NONE, 0, NULL);
}
