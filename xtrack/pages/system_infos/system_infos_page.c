#include "system_infos_page.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "log.h"
#include "page_manager/page_manager.h"
#include "time_format.h"

#define TAG       "system_infos"
#define UPDATE_MS 1000

static uint32_t s_boot_tick;
static int s_mag_tick;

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

static void update_view(page_system_infos_t *page)
{
    system_infos_model_t *model = &page->model;
    char buf[192];

    char time_text[32];
    time_format_duration_ms(model->sport_status.total_time_ms, time_text, sizeof(time_text));
    snprintf(buf, sizeof(buf), "%0.2fkm\n%s\n%0.1fkm/h",
             (double)(model->sport_status.total_distance_m / 1000.0f), time_text,
             (double)model->sport_status.max_speed_kph);
    system_infos_view_set_data(&page->view.sport, buf);

    if (model->gps_info.is_valid) {
        snprintf(buf, sizeof(buf),
                 "%0.6f\n%0.6f\n%0.2fm\n%04u-%02u-%02u\n%02u:%02u:%02u\n%0.1f deg\n%0.1fkm/h",
                 model->gps_info.latitude, model->gps_info.longitude,
                 (double)model->gps_info.altitude, (unsigned)model->clock_info.year,
                 (unsigned)model->clock_info.month, (unsigned)model->clock_info.day,
                 (unsigned)model->clock_info.hour, (unsigned)model->clock_info.minute,
                 (unsigned)model->clock_info.second, (double)model->gps_info.course,
                 (double)model->gps_info.speed);
    } else {
        snprintf(buf, sizeof(buf), "--\n--\n--\n--\n--\n--\n--");
    }
    system_infos_view_set_data(&page->view.gps, buf);

    s_mag_tick++;
    const float direction = fmodf(s_mag_tick * 7.3f, 360.0f);
    snprintf(buf, sizeof(buf), "%0.1f deg\n%d\n%d\n%d", (double)direction, (rand() % 2001) - 1000,
             (rand() % 2001) - 1000, (rand() % 2001) - 1000);
    system_infos_view_set_data(&page->view.mag, buf);

    snprintf(buf, sizeof(buf), "%d\n%d\n%d\n%d\n%d\n%d\n%d", (int)(lv_tick_get() / 100) % 10000,
             (int)(lv_tick_get() % 1000), (int)((lv_tick_get() / 10) % 1000),
             (int)((lv_tick_get() / 100) % 1000), (int)((lv_tick_get() / 20) % 1000),
             (int)((lv_tick_get() / 30) % 1000), (int)((lv_tick_get() / 40) % 1000));
    system_infos_view_set_data(&page->view.imu, buf);

    snprintf(buf, sizeof(buf), "%04u-%02u-%02u\n%02u:%02u:%02u", (unsigned)model->clock_info.year,
             (unsigned)model->clock_info.month, (unsigned)model->clock_info.day,
             (unsigned)model->clock_info.hour, (unsigned)model->clock_info.minute,
             (unsigned)model->clock_info.second);
    system_infos_view_set_data(&page->view.rtc, buf);

    snprintf(buf, sizeof(buf), "%u%%\n%0.2fV\n%s", (unsigned)model->power_info.percentage,
             (double)model->power_info.voltage / 1000.0f,
             model->power_info.is_charging ? "CHARGE" : "DISCHARGE");
    system_infos_view_set_data(&page->view.battery, buf);

    system_infos_view_set_data(&page->view.storage, "OK\n128 MB\nFAT32\nSTDC");

    const uint32_t boot_sec = (lv_tick_get() - s_boot_tick) / 1000;
    snprintf(buf, sizeof(buf), "X-TRACK v2.7\ncrossboard\nLVGL 9.5\n%02u:%02u:%02u\nGCC\n" __DATE__,
             (unsigned)(boot_sec / 3600), (unsigned)((boot_sec / 60) % 60),
             (unsigned)(boot_sec % 60));
    system_infos_view_set_data(&page->view.system, buf);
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

    if (s_boot_tick == 0) {
        s_boot_tick = lv_tick_get();
    }

    system_infos_model_init(&page->model, g_data_center);
    system_infos_model_pull(&page->model);
    update_view(page);

    system_infos_item_t *items = (system_infos_item_t *)&page->view.sport;
    for (int i = 0; i < SYSTEM_INFOS_ITEM_COUNT; i++) {
        lv_obj_add_event_cb(items[i].icon, on_item_press, LV_EVENT_PRESSED, page);
    }
    lv_obj_add_event_cb(base->root, on_root_click, LV_EVENT_CLICKED, page);
}

static void on_will_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    lv_group_t *group         = lv_group_get_default();

    system_infos_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_BLACK);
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

    page->last_focus = page->view.sport.icon;
    if (group != NULL) {
        lv_group_focus_obj(page->view.sport.icon);
    }
}

static void on_did_appear(page_t *base)
{
    page_system_infos_t *page = (page_system_infos_t *)base;
    lv_group_t *group         = lv_group_get_default();
    if (group != NULL) {
        lv_group_focus_obj(page->view.sport.icon);
    }
    scroll_to_icon(page->view.sport.icon);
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
