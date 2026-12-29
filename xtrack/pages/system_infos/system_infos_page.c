#include "system_infos_page.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "log.h"
#include "lvgl.h"
#include "page_manager/page_manager.h"
#include "time_format.h"

#define TAG       "system_infos"
#define UPDATE_MS 1000

#define CARD_TEXT_CHARS 192
#define TIME_TEXT_CHARS 32
#define UPTIME_CHARS    24
#define FIELD_CHARS     16
#define SIZE_CHARS      24
#define VOLTAGE_DIV     1000.0
#define PERCENT_MAX     100
#define FORMAT_KM       1000.0f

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

static void scroll_to_icon(lv_obj_t *icon)
{
    if (icon == NULL) {
        return;
    }
    lv_obj_t *cont = lv_obj_get_parent(icon);
    lv_obj_scroll_to_y(lv_obj_get_parent(cont), lv_obj_get_y(cont), LV_ANIM_ON);
}

static void on_focus_cb(lv_group_t *group)
{
    lv_obj_t *icon = lv_group_get_focused(group);
    scroll_to_icon(icon);
}

static void on_item_press(lv_event_t *event)
{
    page_system_infos_t *page = lv_event_get_user_data(event);
    lv_obj_t *icon            = lv_event_get_current_target(event);

    if (page->last_focus == icon) {
        pm_pop(page->base.manager);
        return;
    }

    page->last_focus = icon;
    scroll_to_icon(icon);
    lv_group_focus_obj(icon);
}

static void on_root_click(lv_event_t *event)
{
    page_system_infos_t *page = lv_event_get_user_data(event);
    pm_pop(page->base.manager);
}

static const char *power_state_text(const hal_power_info_t *power)
{
    if (!power->valid) {
        return "N/A";
    }
    if (!power->battery_present) {
        return "NO BATTERY";
    }
    switch (power->power_state) {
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

static const char *charge_state_text(const hal_power_info_t *power)
{
    if (!power->valid || !power->battery_present) {
        return "N/A";
    }
    switch (power->charge_state) {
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

static void format_millivolts(int32_t millivolts, char *out, size_t out_size)
{
    if (millivolts < 0) {
        snprintf(out, out_size, "N/A");
        return;
    }
    snprintf(out, out_size, "%0.2f V", (double)millivolts / VOLTAGE_DIV);
}

static void format_bytes(uint64_t bytes, char *out, size_t out_size)
{
    const double gib = (double)bytes / (1024.0 * 1024.0 * 1024.0);
    const double mib = (double)bytes / (1024.0 * 1024.0);
    const double kib = (double)bytes / 1024.0;

    if (bytes >= 1024ULL * 1024ULL * 1024ULL) {
        snprintf(out, out_size, "%0.1f GB", gib);
    } else if (bytes >= 1024ULL * 1024ULL) {
        snprintf(out, out_size, "%0.1f MB", mib);
    } else if (bytes >= 1024ULL) {
        snprintf(out, out_size, "%0.1f KB", kib);
    } else {
        snprintf(out, out_size, "%llu B", (unsigned long long)bytes);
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

static const char *storage_fs_text(hal_storage_fs_t fs_type)
{
    switch (fs_type) {
    case HAL_STORAGE_FS_FATFS:
        return "FATFS";
    case HAL_STORAGE_FS_HOST:
        return "HOST";
    default:
        return "N/A";
    }
}

static void format_storage(char *out, size_t out_size, const hal_storage_info_t *storage)
{
    if (!storage->mounted) {
        snprintf(out, out_size, "N/A\nN/A\nN/A\nN/A\nN/A");
        return;
    }

    char size[SIZE_CHARS];
    char free_size[SIZE_CHARS];
    format_bytes(storage->total_bytes, size, sizeof(size));
    format_bytes(storage->free_bytes, free_size, sizeof(free_size));
    snprintf(out, out_size, "OK\n%s\n%s\n%s\n%s", size, free_size, storage_type_text(storage->type),
             storage_fs_text(storage->fs_type));
}

static void format_power_usage(const hal_power_info_t *power, char *out, size_t out_size)
{
    if (!power->valid || !power->battery_present || power->percent < 0 ||
        power->percent > PERCENT_MAX) {
        snprintf(out, out_size, "N/A");
        return;
    }
    snprintf(out, out_size, "%d%%", (int)power->percent);
}

static void format_power_usb(const hal_power_info_t *power, char *out, size_t out_size)
{
    if (!power->usb_present) {
        snprintf(out, out_size, "NONE");
        return;
    }
    format_millivolts(power->vbus_voltage_mv, out, out_size);
}

static void format_power_temperature(const hal_power_info_t *power, char *out, size_t out_size)
{
    if (!power->pmu_temp_valid) {
        snprintf(out, out_size, "N/A");
        return;
    }
    const int32_t temp  = power->pmu_temp_c_x10;
    const char *sign    = temp < 0 ? "-" : "";
    const int32_t abs_t = temp < 0 ? -temp : temp;
    snprintf(out, out_size, "%s%d.%d C", sign, (int)(abs_t / 10), (int)(abs_t % 10));
}

static void format_power(char *out, size_t out_size, const hal_power_info_t *power)
{
    char usage[FIELD_CHARS];
    char voltage[FIELD_CHARS];
    char usb[FIELD_CHARS];
    char system[FIELD_CHARS];
    char temperature[FIELD_CHARS];

    if (!power->valid) {
        snprintf(usage, sizeof(usage), "N/A");
        snprintf(voltage, sizeof(voltage), "N/A");
        snprintf(usb, sizeof(usb), "N/A");
        snprintf(system, sizeof(system), "N/A");
        snprintf(temperature, sizeof(temperature), "N/A");
    } else {
        format_power_usage(power, usage, sizeof(usage));
        if (power->battery_present) {
            format_millivolts(power->voltage_mv, voltage, sizeof(voltage));
        } else {
            snprintf(voltage, sizeof(voltage), "N/A");
        }
        format_power_usb(power, usb, sizeof(usb));
        format_millivolts(power->system_voltage_mv, system, sizeof(system));
        format_power_temperature(power, temperature, sizeof(temperature));
    }

    snprintf(out, out_size, "%s\n%s\n%s\n%s\n%s\n%s\n%s", power_state_text(power),
             charge_state_text(power), usage, voltage, usb, system, temperature);
}

static void update_sport(page_system_infos_t *page, char *buf, size_t buf_size)
{
    const sport_status_t *status = &page->model.sport_status;
    char time_text[TIME_TEXT_CHARS];
    time_format_duration_ms(status->total_time_ms, time_text, sizeof(time_text));
    snprintf(buf, buf_size, "%0.2fkm\n%s\n%0.1fkm/h",
             (double)(status->total_distance_m / FORMAT_KM), time_text,
             (double)status->max_speed_kph);
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_SPORT], buf);
}

static void update_gps(page_system_infos_t *page, char *buf, size_t buf_size)
{
    const hal_gps_info_t *gps = &page->model.gps_info;
    if (!gps->is_valid) {
        snprintf(buf, buf_size, "N/A\nN/A\nN/A\nN/A\nN/A\nN/A\nN/A");
    } else {
        snprintf(buf, buf_size, "%0.6f\n%0.6f\n%0.2fm\nN/A\nN/A\n%0.1f deg\n%0.1fkm/h",
                 gps->latitude, gps->longitude, (double)gps->altitude, (double)gps->course,
                 (double)gps->speed);
    }
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_GPS], buf);
}

static void update_mag(page_system_infos_t *page, char *buf, size_t buf_size)
{
    const hal_mag_info_t *mag = &page->model.mag_info;
    if (!mag->valid) {
        snprintf(buf, buf_size, "N/A\nN/A\nN/A\nN/A");
    } else {
        snprintf(buf, buf_size, "%0.1f deg\n%d\n%d\n%d", (double)mag->heading_deg, (int)mag->x,
                 (int)mag->y, (int)mag->z);
    }
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_MAG], buf);
}

static void update_imu(page_system_infos_t *page, char *buf, size_t buf_size)
{
    const hal_imu_info_t *imu = &page->model.imu_info;
    if (!imu->valid) {
        snprintf(buf, buf_size, "N/A\nN/A\nN/A\nN/A\nN/A\nN/A\nN/A");
    } else {
        char step[FIELD_CHARS];
        if (imu->steps_valid) {
            snprintf(step, sizeof(step), "%lu", (unsigned long)imu->steps);
        } else {
            snprintf(step, sizeof(step), "N/A");
        }
        snprintf(buf, buf_size, "%s\n%0.2f\n%0.2f\n%0.2f\n%0.2f\n%0.2f\n%0.2f", step,
                 (double)imu->accel_mps2_x, (double)imu->accel_mps2_y, (double)imu->accel_mps2_z,
                 (double)imu->gyro_rads_x, (double)imu->gyro_rads_y, (double)imu->gyro_rads_z);
    }
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_IMU], buf);
}

static void update_rtc(page_system_infos_t *page, char *buf, size_t buf_size)
{
    const hal_clock_info_t *clock = &page->model.clock_info;
    if (!clock->valid) {
        snprintf(buf, buf_size, "N/A\nN/A");
    } else {
        snprintf(buf, buf_size, "%04u-%02u-%02u\n%02u:%02u:%02u", (unsigned)clock->year,
                 (unsigned)clock->month, (unsigned)clock->day, (unsigned)clock->hour,
                 (unsigned)clock->minute, (unsigned)clock->second);
    }
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_RTC], buf);
}

static void update_system(page_system_infos_t *page, char *buf, size_t buf_size)
{
    char uptime[UPTIME_CHARS];
    time_format_duration_ms((uint64_t)lv_tick_get(), uptime, sizeof(uptime));
    snprintf(buf, buf_size, "X-TRACK v2.7\ncrossboard\nv%u.%u.%u\n%s\n%s\n%s\n%s\n%s",
             (unsigned)LVGL_VERSION_MAJOR, (unsigned)LVGL_VERSION_MINOR,
             (unsigned)LVGL_VERSION_PATCH, uptime, COMPILER_NAME, COMPILER_VERSION, __DATE__,
             __TIME__);
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_SYSTEM], buf);
}

static void update_view(page_system_infos_t *page)
{
    char buf[CARD_TEXT_CHARS];

    update_sport(page, buf, sizeof(buf));
    update_gps(page, buf, sizeof(buf));
    update_mag(page, buf, sizeof(buf));
    update_imu(page, buf, sizeof(buf));
    update_rtc(page, buf, sizeof(buf));
    format_power(buf, sizeof(buf), &page->model.power_info);
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_BATTERY], buf);
    format_storage(buf, sizeof(buf), &page->model.storage_info);
    system_infos_view_set_data(&page->view.items[SYSTEM_INFOS_ITEM_STORAGE], buf);
    update_system(page, buf, sizeof(buf));
}

static void on_timer(lv_timer_t *timer)
{
    page_system_infos_t *page = lv_timer_get_user_data(timer);
    system_infos_model_pull(&page->model);
    update_view(page);
}

static void on_load(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;

    system_infos_view_create(&page->view, base->root);

    system_infos_model_init(&page->model, g_data_center);
    system_infos_model_pull(&page->model);
    update_view(page);

    for (int i = 0; i < SYSTEM_INFOS_ITEM_COUNT; i++) {
        lv_obj_add_event_cb(page->view.items[i].icon, on_item_press, LV_EVENT_PRESSED, page);
    }
    lv_obj_add_event_cb(base->root, on_root_click, LV_EVENT_CLICKED, page);
}

static void on_will_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    lv_group_t *group         = lv_group_get_default();

    /* SystemInfos has a black background; keep the status bar transparent so it blends in. */
    system_infos_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_TRANSP);
    page->timer = lv_timer_create(on_timer, UPDATE_MS, page);
    if (page->timer != NULL) {
        lv_timer_ready(page->timer);
    }

    system_infos_view_group_init(&page->view, group);
    if (group != NULL) {
        lv_group_set_focus_cb(group, on_focus_cb);
    }

    lv_obj_scroll_to_y(page->view.viewport, -lv_obj_get_height(page->view.viewport), LV_ANIM_OFF);
    lv_obj_set_style_opa(base->root, LV_OPA_TRANSP, 0);
    lv_obj_fade_in(base->root, 300, 0);

    page->last_focus = page->view.items[SYSTEM_INFOS_ITEM_SPORT].icon;
    if (group != NULL) {
        lv_group_focus_obj(page->last_focus);
    }
}

static void on_did_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    lv_group_t *group         = lv_group_get_default();
    if (group != NULL) {
        lv_group_focus_obj(page->view.items[SYSTEM_INFOS_ITEM_SPORT].icon);
    }
    scroll_to_icon(page->view.items[SYSTEM_INFOS_ITEM_SPORT].icon);
}

static void on_will_disappear(page_t *base)
{
    lv_obj_fade_out(base->root, 300, 0);
}

static void on_did_disappear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    lv_group_t *group         = lv_group_get_default();

    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
    if (group != NULL) {
        system_infos_view_group_deinit(&page->view, group);
        lv_group_set_focus_cb(group, NULL);
    }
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
}
