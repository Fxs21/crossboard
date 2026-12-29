#include "livemap_page.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "log.h"
#include "time_format.h"

#define TAG              "livemap"
#define UPDATE_PERIOD_MS 100

static void update_view(page_livemap_t *page)
{
    char text[32];
    const sport_status_t *sport = &page->model.sport_status;

    lv_label_set_text_fmt(page->view.sport_info.label_speed, "%02d", (int)sport->speed_kph);

    snprintf(text, sizeof(text), "%0.1f km", (double)(sport->single_distance_m / 1000.0f));
    lv_label_set_text(page->view.sport_info.label_trip, text);

    time_format_duration_ms(sport->single_time_ms, text, sizeof(text));
    lv_label_set_text(page->view.sport_info.label_time, text);

    /*
     * No valid fix: show the SysConfig default location, like upstream
     * X-Track's LiveMapModel::GetGPS_Info() does.  The coordinates come from
     * the SysConfig node, not from this page.
     */
    const hal_gps_info_t *gps = &page->model.gps_info;
    if (gps->is_valid) {
        livemap_view_set_position(&page->view, gps->latitude, gps->longitude, gps->course);
    } else if (page->model.sys_config.latitude != 0.0f ||
               page->model.sys_config.longitude != 0.0f) {
        livemap_view_set_position(&page->view, (double)page->model.sys_config.latitude,
                                  (double)page->model.sys_config.longitude, 0.0f);
    }
}

static void on_timer(lv_timer_t *timer)
{
    page_livemap_t *page = lv_timer_get_user_data(timer);
    livemap_model_pull(&page->model);
    update_view(page);
}

static void on_home_click(lv_event_t *event)
{
    page_t *page = lv_event_get_user_data(event);

    /*
     * LiveMap is pushed directly from Dialplate, so popping restores the
     * Dialplate home page and lets PageManager run the normal pop exit
     * animation (slide down + root fade-out).  pm_back_home() force-unloads
     * without animation, which is why the exit transition had disappeared.
     */
    pm_pop(page->manager);
}

static void zoom_group_attach(page_livemap_t *page)
{
    lv_group_t *group   = lv_group_get_default();
    lv_obj_t *level_box = page->view.controls.level_box;
    if (group == NULL || level_box == NULL) {
        return;
    }

    /*
     * The simulator turns the mouse wheel into encoder steps on the default
     * group.  Focusing the level box and entering editing mode makes each
     * wheel step send LV_KEY_LEFT/RIGHT to it, which zooms the map.
     */
    lv_group_remove_all_objs(group);
    lv_group_add_obj(group, level_box);
    lv_group_focus_obj(level_box);
    lv_group_set_editing(group, true);
}

static void zoom_group_detach(page_livemap_t *page)
{
    lv_group_t *group   = lv_group_get_default();
    lv_obj_t *level_box = page->view.controls.level_box;
    if (group == NULL || level_box == NULL) {
        return;
    }
    /* Remove only this page's object: the revealed page may already have
     * rebuilt the default group with its own focus targets. */
    if (lv_obj_get_group(level_box) == group) {
        lv_group_set_editing(group, false);
        lv_group_remove_obj(level_box);
    }
}

static void on_load(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;

    livemap_view_create(&page->view, base->root);
    livemap_model_init(&page->model, g_data_center);
    livemap_model_pull(&page->model);
    update_view(page);

    lv_obj_add_event_cb(page->view.controls.home_btn, on_home_click, LV_EVENT_CLICKED, base);
}

static void on_will_appear(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;
    livemap_model_pull(&page->model);
    update_view(page);
}

static void on_did_appear(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;
    livemap_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_BLACK);
    page->timer = lv_timer_create(on_timer, UPDATE_PERIOD_MS, page);
    if (page->timer != NULL) {
        lv_timer_ready(page->timer);
    }

    zoom_group_attach(page);
}

static void on_will_disappear(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;

    lv_obj_fade_out(base->root, 250, 250);
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
}

static void on_did_disappear(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;
    livemap_model_set_status_bar_style(&page->model, STATUS_BAR_STYLE_TRANSP);
    zoom_group_detach(page);
}

static void on_did_unload(page_t *base)
{
    page_livemap_t *page = (page_livemap_t *)base;

    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
    zoom_group_detach(page);
    livemap_model_deinit(&page->model);
    livemap_view_delete(&page->view);
}

void page_livemap_init(page_livemap_t *page)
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
    page_init(&page->base, "LiveMap", vtable);
    page_set_custom_anim(&page->base, LOAD_ANIM_OVER_TOP, 500, lv_anim_path_ease_out);
    page_set_disable_auto_cache(&page->base, true);
}
