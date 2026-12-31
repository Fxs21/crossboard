/**
 * @file  clock_page.c
 * @brief Clock page -- Presenter (wires View + Model)
 */
#include "clock_page.h"

#include <string.h>

#include "app.h"
#include "log.h"
#include "page_manager/page_manager.h"

#define TAG              "clock"
#define UPDATE_PERIOD_MS 20
#define PULL_PERIOD_MS   1000

static void update_view(page_clock_t *page)
{
    if (page->model.account == NULL) {
        return;
    }
    hal_clock_info_t clock;
    memset(&clock, 0, sizeof(clock));
    if (account_pull(page->model.account, "Clock", &clock, sizeof(clock)) == ACCOUNT_OK) {
        page->model.clock = clock;
    }
    clock_view_set_time(&page->view, &page->model.clock);
}

static void on_timer(lv_timer_t *timer)
{
    page_clock_t *page = lv_timer_get_user_data(timer);
    const uint32_t now = lv_tick_get();
    /* Smooth animations run at the LVGL frame rate; the RTC is polled once per
     * second as a fallback for the once-per-second Clock account publish. */
    if (page->last_pull_tick == 0 || now - page->last_pull_tick >= PULL_PERIOD_MS) {
        page->last_pull_tick = now;
        update_view(page);
    }
    clock_view_tick(&page->view, now);
}

static void on_view_gesture(void *user_ctx, clock_view_gesture_t gesture)
{
    page_clock_t *page = user_ctx;
    if (page == NULL) {
        return;
    }
    switch (gesture) {
    case CLOCK_VIEW_GESTURE_LEFT:
        clock_view_next_theme(&page->view);
        LOG_I(TAG, "Clock theme -> %s", clock_view_theme_name(&page->view));
        break;
    case CLOCK_VIEW_GESTURE_RIGHT:
        clock_view_prev_theme(&page->view);
        LOG_I(TAG, "Clock theme -> %s", clock_view_theme_name(&page->view));
        break;
    case CLOCK_VIEW_GESTURE_UP:
        LOG_I(TAG, "Clock swipe up -> Dialplate");
        pm_pop(page->base.manager);
        break;
    default:
        break;
    }
}

static int on_model_event(account_t *account, account_event_param_t *param)
{
    page_clock_t *page = account->user_data;
    if (page == NULL || param->event != ACCOUNT_EVENT_PUB_PUBLISH) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }
    if (strcmp(param->tran->id, "Clock") == 0 && param->size == sizeof(page->model.clock)) {
        memcpy(&page->model.clock, param->data, sizeof(page->model.clock));
        clock_view_set_time(&page->view, &page->model.clock);
        return ACCOUNT_OK;
    }
    return ACCOUNT_ERR_UNSUPPORTED;
}

static void on_load(page_t *base)
{
    page_clock_t *page = (page_clock_t *)base;

    page->view.root = NULL;
    clock_view_create(&page->view, base->root, on_view_gesture, page);
    page->model.account = account_create(g_data_center, "ClockPage", 0, page);
    if (page->model.account != NULL) {
        account_subscribe(page->model.account, "Clock");
        account_set_callback(page->model.account, on_model_event);
    }
    memset(&page->model.clock, 0, sizeof(page->model.clock));
    update_view(page);
}

static void on_will_appear(page_t *base)
{
    page_clock_t *page = (page_clock_t *)base;
    lv_obj_clear_flag(base->root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(base->root, LV_OPA_COVER, 0);
    update_view(page);
}

static void on_did_appear(page_t *base)
{
    page_clock_t *page   = (page_clock_t *)base;
    page->timer          = lv_timer_create(on_timer, UPDATE_PERIOD_MS, page);
    page->last_pull_tick = 0;
    if (page->timer != NULL) {
        lv_timer_ready(page->timer);
    }
    LOG_I(TAG, "Clock page appeared (%s)", clock_view_theme_name(&page->view));
}

static void on_will_disappear(page_t *base)
{
    page_clock_t *page = (page_clock_t *)base;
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
    page_clock_t *page = (page_clock_t *)base;
    if (page->timer != NULL) {
        lv_timer_delete(page->timer);
        page->timer = NULL;
    }
    if (page->model.account != NULL) {
        account_destroy(page->model.account);
        page->model.account = NULL;
    }
    clock_view_delete(&page->view);
}

void page_clock_init(page_clock_t *page)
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
    page_init(&page->base, "Clock", vtable);
    page_set_custom_anim(&page->base, LOAD_ANIM_NONE, 0, NULL);
}
