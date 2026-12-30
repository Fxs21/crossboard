#include "dialplate_page.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "page_manager/page_manager.h"
#include "time_format.h"

#define UPDATE_PERIOD_MS 1000

static void update_view(page_dialplate_t *page)
{
    char text[32];
    const sport_status_t *sport = &page->model.sport_status;

    lv_label_set_text_fmt(page->view.top_info.label_speed, "%02d", (int)sport->speed_kph);

    snprintf(text, sizeof(text), "%0.1f km/h", (double)sport->avg_speed_kph);
    lv_label_set_text(page->view.bottom_info.grp[0].label_value, text);

    time_format_duration_ms(sport->single_time_ms, text, sizeof(text));
    lv_label_set_text(page->view.bottom_info.grp[1].label_value, text);

    snprintf(text, sizeof(text), "%0.1f km", (double)(sport->single_distance_m / 1000.0f));
    lv_label_set_text(page->view.bottom_info.grp[2].label_value, text);

    lv_label_set_text_fmt(page->view.bottom_info.grp[3].label_value, "%d k",
                          (int)sport->single_calorie);
}

static void on_update_timer(lv_timer_t *timer)
{
    page_dialplate_t *page = lv_timer_get_user_data(timer);
    update_view(page);
}

static void push_page(lv_event_t *event, const char *page_name)
{
    page_t *page = lv_event_get_user_data(event);
    pm_push(page->manager, page_name, NULL);
}

static void on_map_click(lv_event_t *event)
{
    push_page(event, "LiveMap");
}

static void on_menu_click(lv_event_t *event)
{
    push_page(event, "SystemInfos");
}

static void on_brightness_click(lv_event_t *event)
{
    push_page(event, "Brightness");
}

static void on_load(page_t *base)
{
    page_dialplate_t *page = (page_dialplate_t *)base;

    page->last_focus = NULL;
    dialplate_view_create(&page->view, base->root);
    dialplate_model_init(&page->model, g_data_center);

    dialplate_model_pull_gps(&page->model);
    dialplate_model_pull_sport_status(&page->model);
    update_view(page);

    lv_obj_add_event_cb(page->view.btn_cont.btn_map, on_map_click, LV_EVENT_CLICKED, page);
    lv_obj_add_event_cb(page->view.btn_cont.btn_menu, on_menu_click, LV_EVENT_CLICKED, page);
    lv_obj_add_event_cb(page->view.btn_cont.btn_brightness, on_brightness_click, LV_EVENT_CLICKED, page);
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
        lv_group_add_obj(group, page->view.btn_cont.btn_map);
        lv_group_add_obj(group, page->view.btn_cont.btn_rec);
        lv_group_add_obj(group, page->view.btn_cont.btn_menu);
        lv_group_add_obj(group, page->view.btn_cont.btn_brightness);
        lv_group_focus_obj(page->last_focus != NULL ? page->last_focus
                                                    : page->view.btn_cont.btn_rec);
    }

    dialplate_model_pull_sport_status(&page->model);
    update_view(page);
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
