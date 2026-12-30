#include "brightness_page.h"

#include <stdbool.h>
#include <string.h>

#include "hal/hal_backlight.h"
#include "log.h"
#include "page_manager/page_manager.h"

#define TAG "brightness"

#define PERCENT_MAX      100

static void apply_brightness(page_brightness_t *page, uint8_t percent)
{
    if (percent > PERCENT_MAX) {
        percent = PERCENT_MAX;
    }
    if (hal_backlight_set_percent(percent)) {
        page->percent = percent;
        brightness_view_set_percent(&page->view, percent);
    } else {
        LOG_W(TAG, "cannot set brightness %u%%", (unsigned)percent);
        brightness_view_set_percent(&page->view, page->percent);
    }
}

static void on_slider_changed(lv_event_t *event)
{
    page_brightness_t *page = lv_event_get_user_data(event);
    lv_obj_t *slider        = lv_event_get_current_target(event);
    apply_brightness(page, (uint8_t)lv_slider_get_value(slider));
}

static void on_root_click(lv_event_t *event)
{
    page_brightness_t *page = lv_event_get_user_data(event);
    pm_pop(page->base.manager);
}

static void on_load(page_t *base)
{
    page_brightness_t *page = (page_brightness_t *)base;

    brightness_view_create(&page->view, base->root);
    page->percent = hal_backlight_get_percent();
    brightness_view_set_percent(&page->view, page->percent);

    lv_obj_add_event_cb(page->view.slider, on_slider_changed, LV_EVENT_VALUE_CHANGED, page);
    lv_obj_add_event_cb(base->root, on_root_click, LV_EVENT_CLICKED, page);
}

static void on_will_appear(page_t *base)
{
    lv_obj_t *root = base->root;

    lv_obj_clear_flag(root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(root, LV_OPA_TRANSP, 0);
    lv_obj_fade_in(root, 300, 0);
}

static void on_will_disappear(page_t *base)
{
    lv_obj_fade_out(base->root, 200, 0);
}

static void on_did_unload(page_t *base)
{
    page_brightness_t *page = (page_brightness_t *)base;

    brightness_view_delete(&page->view);
}

void page_brightness_init(page_brightness_t *page)
{
    memset(page, 0, sizeof(*page));
    page_vtable_t vtable = {
        .on_load           = on_load,
        .on_will_appear    = on_will_appear,
        .on_will_disappear = on_will_disappear,
        .on_did_unload     = on_did_unload,
    };
    page_init(&page->base, "Brightness", vtable);
    page_set_custom_anim(&page->base, LOAD_ANIM_NONE, 0, NULL);
}
