#include "dialplate_page.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "page_manager/page_manager.h"
#include "time_format.h"

#define UPDATE_PERIOD_MS 1000

static void update_debug_view(page_dialplate_t *page)
{
    char text[128];
    char uptime[24];
    const hal_clock_info_t *clock = &page->model.clock_info;

    if (clock->valid) {
        lv_label_set_text_fmt(page->view.debug.label_time, "%02d:%02d", (int)clock->hour,
                              (int)clock->minute);
        snprintf(text, sizeof(text), "%04u-%02u-%02u", (unsigned)clock->year,
                 (unsigned)clock->month, (unsigned)clock->day);
        lv_label_set_text(page->view.debug.label_datetime, text);
    } else {
        lv_label_set_text(page->view.debug.label_time, "--:--");
        lv_label_set_text(page->view.debug.label_datetime, "--- --");
    }

    time_format_duration_ms((uint64_t)lv_tick_get(), uptime, sizeof(uptime));
    char gps_line[32];
    if (page->model.gps_info.is_valid) {
        snprintf(gps_line, sizeof(gps_line), "GPS %d SAT", (int)page->model.gps_info.satellites);
    } else {
        snprintf(gps_line, sizeof(gps_line), "GPS N/A");
    }
    char bat_line[32];
    if (page->model.power_info.valid && page->model.power_info.battery_present &&
        page->model.power_info.percent >= 0) {
        snprintf(bat_line, sizeof(bat_line), "BAT %d%%", (int)page->model.power_info.percent);
    } else {
        snprintf(bat_line, sizeof(bat_line), "BAT N/A");
    }
    snprintf(text, sizeof(text), "UP %s\n%s\n%s", uptime, gps_line, bat_line);
    lv_label_set_text(page->view.debug.label_debug, text);
}

static void on_update_timer(lv_timer_t *timer)
{
    page_dialplate_t *page = lv_timer_get_user_data(timer);

    dialplate_model_pull(&page->model);
    update_debug_view(page);
}

static void push_page(lv_event_t *event, const char *page_name)
{
    page_t *page = lv_event_get_user_data(event);
    pm_push(page->manager, page_name, NULL);
}

static void on_welcome_click(lv_event_t *event)
{
    push_page(event, "Startup");
}

static void on_clock_click(lv_event_t *event)
{
    push_page(event, "Clock");
}

static void on_map_click(lv_event_t *event)
{
    push_page(event, "LiveMap");
}

static void on_system_info_click(lv_event_t *event)
{
    push_page(event, "SystemInfos");
}

static void on_settings_click(lv_event_t *event)
{
    push_page(event, "Settings");
}

static void on_load(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;

    page->last_focus = NULL;
    dialplate_view_create(&page->view, base->root);
    dialplate_model_init(&page->model, g_data_center);
    dialplate_model_pull(&page->model);
    update_debug_view(page);

    lv_obj_add_event_cb(page->view.entries.btn_welcome, on_welcome_click, LV_EVENT_CLICKED, page);
    lv_obj_add_event_cb(page->view.entries.btn_clock, on_clock_click, LV_EVENT_CLICKED, page);
    lv_obj_add_event_cb(page->view.entries.btn_map, on_map_click, LV_EVENT_CLICKED, page);
    lv_obj_add_event_cb(page->view.entries.btn_system_info, on_system_info_click, LV_EVENT_CLICKED,
                        page);
    lv_obj_add_event_cb(page->view.entries.btn_settings, on_settings_click, LV_EVENT_CLICKED, page);
}

static void on_will_appear(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;
    lv_indev_t *indev      = lv_indev_active();
    if (indev != NULL) {
        lv_indev_wait_release(indev);
    }

    lv_group_t *group = lv_group_get_default();
    if (group != NULL) {
        lv_group_set_wrap(group, false);
        lv_group_remove_all_objs(group);
        lv_group_add_obj(group, page->view.entries.btn_welcome);
        lv_group_add_obj(group, page->view.entries.btn_clock);
        lv_group_add_obj(group, page->view.entries.btn_map);
        lv_group_add_obj(group, page->view.entries.btn_system_info);
        lv_group_add_obj(group, page->view.entries.btn_settings);
        lv_group_focus_obj(page->last_focus != NULL ? page->last_focus
                                                    : page->view.entries.btn_welcome);
    }

    dialplate_model_pull(&page->model);
    update_debug_view(page);
    dialplate_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_TRANSP);
    dialplate_view_appear_animation_start(&page->view);
}

static void on_did_appear(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;
    page->timer            = lv_timer_create(on_update_timer, UPDATE_PERIOD_MS, page);
}

static void on_will_disappear(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;
    lv_group_t *group      = lv_group_get_default();
    if (group != NULL) {
        page->last_focus = lv_group_get_focused(group);
        lv_group_remove_all_objs(group);
    }
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
}

static void on_did_unload(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
    dialplate_model_deinit(&page->model);
    dialplate_view_delete(&page->view);
}

void page_dialplate_init(page_dialplate_t *page)
{
    memset(page, 0, sizeof(*page));
    page_vtable_t vtable = {
        .on_load           = on_load,
        .on_will_appear    = on_will_appear,
        .on_did_appear     = on_did_appear,
        .on_will_disappear = on_will_disappear,
        .on_did_unload     = on_did_unload,
    };
    page_init(&page->base, "Dialplate", vtable);
    page_set_custom_anim(&page->base, LOAD_ANIM_NONE, 0, NULL);
}
