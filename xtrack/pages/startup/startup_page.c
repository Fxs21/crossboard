/**
 * @file startup_page.c
 * @brief Startup page -- Presenter (bridges View and Model)
 *
 * Lifecycle (X-Track pattern):
 *   on_load          -> View.Create + Model.Init + frame timer
 *   timer fires      -> decode next Welcome frame, set next frame delay
 *   animation clears -> Dialplate: replace when booting, pop when replayed from home
 *   on_did_disappear -> show the status bar
 *   on_unload        -> timer deleted, View.Delete, Model.Deinit
 */
#include "startup_page.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app.h"
#include "log.h"

#define TAG                 "startup"
#define STARTUP_FALLBACK_MS 500u

static void leave_animation(page_startup_t *p)
{
    if (p->is_replay) {
        pm_pop(p->base.manager);
    } else {
        pm_replace(p->base.manager, "Dialplate", NULL);
    }
}

static void on_play_tick(lv_timer_t *timer)
{
    page_startup_t *p = (page_startup_t *)lv_timer_get_user_data(timer);
    if (p == NULL || p->base.manager == NULL) {
        return;
    }

    bool finished     = false;
    uint32_t delay_ms = 0;
    const bool ok     = startup_view_next_frame(&p->view, &finished, &delay_ms);
    if (!ok || finished) {
        if (p->play_timer != NULL) {
            lv_timer_delete(p->play_timer);
            p->play_timer = NULL;
        }
        if (ok) {
            LOG_I(TAG, "Welcome animation finished, leaving for Dialplate");
        } else {
            LOG_W(TAG, "Welcome animation ended early, leaving for Dialplate");
        }
        leave_animation(p);
        return;
    }
    lv_timer_set_period(timer, delay_ms);
}

static void on_fallback_tick(lv_timer_t *timer)
{
    page_startup_t *p = (page_startup_t *)lv_timer_get_user_data(timer);
    if (p == NULL || p->base.manager == NULL) {
        return;
    }
    p->fallback_timer = NULL;
    LOG_I(TAG, "Startup fallback timer fired, leaving for Dialplate");
    leave_animation(p);
}

static void start_fallback_timer(page_t *page)
{
    page_startup_t *p = (page_startup_t *)page;
    lv_timer_t *timer = lv_timer_create(on_fallback_tick, STARTUP_FALLBACK_MS, page);
    if (timer == NULL) {
        LOG_E(TAG, "cannot create startup fallback timer");
        leave_animation(p);
        return;
    }
    lv_timer_set_repeat_count(timer, 1);
    p->fallback_timer = timer;
}

static void on_load(page_t *page)
{
    page_startup_t *p = (page_startup_t *)page;

    p->play_timer     = NULL;
    p->fallback_timer = NULL;
    p->is_replay =
        p->base.manager != NULL && pm_top(p->base.manager) == page && pm_depth(p->base.manager) > 1;
    p->model.account = NULL; /* model_init will set it */
    startup_model_init(&p->model, g_data_center);
    if (!startup_view_create(&p->view, page->root)) {
        start_fallback_timer(page);
        return;
    }

    LOG_I(TAG, "Welcome animation started: %ux%u, %u frames, %u ms",
          (unsigned)welcome_anim_info.width, (unsigned)welcome_anim_info.height,
          (unsigned)welcome_anim_info.frame_count, (unsigned)welcome_anim_info.total_duration_ms);
    lv_timer_t *timer = lv_timer_create(on_play_tick, p->view.next_delay_ms, page);
    if (timer == NULL) {
        LOG_E(TAG, "cannot create Welcome animation timer");
        startup_view_delete(&p->view);
        start_fallback_timer(page);
        return;
    }
    p->play_timer = timer;
}

static void on_did_disappear(page_t *page)
{
    page_startup_t *p = (page_startup_t *)page;

    /* The boot splash reveals the status bar once on the home screen. A replay
     * from the home-page entry is a normal page transition and must stay
     * immersive: the bar only returns on a fresh home-screen touch. */
    if (!p->is_replay) {
        startup_model_show_status_bar(&p->model);
    }
}

static void on_unload(page_t *page)
{
    page_startup_t *p = (page_startup_t *)page;

    if (p->play_timer != NULL) {
        lv_timer_delete(p->play_timer);
        p->play_timer = NULL;
    }
    if (p->fallback_timer != NULL) {
        lv_timer_delete(p->fallback_timer);
        p->fallback_timer = NULL;
    }
    startup_view_delete(&p->view);
    startup_model_deinit(&p->model);
}

static const page_vtable_t startup_vtable = {
    .on_load          = on_load,
    .on_did_disappear = on_did_disappear,
    .on_unload        = on_unload,
};

void page_startup_init(page_startup_t *p)
{
    page_init(&p->base, "Startup", startup_vtable);

    /* Match X-Track: no cache, no entry animation */
    page_set_disable_auto_cache(&p->base, true);
    page_set_custom_anim(&p->base, LOAD_ANIM_NONE, 0, NULL);
}
