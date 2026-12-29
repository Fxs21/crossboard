/**
 * @file pm_anim.c
 * @brief Animation parameter resolution, attribute table, and animation starter
 *
 * Provides per-page animation parameter resolution (fallback chain:
 * page override -> global default -> hard default).  The animation
 * attribute table (pm_get_anim_attr) maps each load_anim_t to concrete
 * start/end positions for push/pop enter/exit roles.
 *
 * pm_anim_start is the unified entry point for both entering and exiting
 * page animations, called from pm_state.c exec_will_appear/exec_will_disappear.
 */
#include "pm_internal.h"
#include "log.h"
#include <string.h>

#define TAG "page_manager"

#define PM_ANIM_TIME_DEFAULT 300
#define PM_ANIM_TIME_MIN     1

load_anim_t page_anim_type(page_t *page)
{
    if (page->priv.anim.override.active) {
        return page->priv.anim.override.anim_type;
    }
    return page->manager->anim_type;
}

uint16_t page_anim_time(page_t *page)
{
    if (page->priv.anim.override.active && page->priv.anim.override.anim_time > 0) {
        return page->priv.anim.override.anim_time;
    }
    return page->manager->anim_time ? page->manager->anim_time : PM_ANIM_TIME_DEFAULT;
}

lv_anim_path_cb_t page_anim_path(page_t *page)
{
    if (page->priv.anim.override.active && page->priv.anim.override.anim_path != NULL) {
        return page->priv.anim.override.anim_path;
    }
    return page->manager->anim_path ? page->manager->anim_path : lv_anim_path_ease_out;
}

typedef struct pm_anim_attr_t {
    bool is_slide; /* false = opacity animation */
    bool is_hor;
    bool is_vert;
    int32_t push_enter_start, push_enter_end;
    int32_t push_exit_start, push_exit_end;
    int32_t pop_enter_start, pop_enter_end;
    int32_t pop_exit_start, pop_exit_end;
} pm_anim_attr_t;

/* Scale symbolic values by screen dimensions */
#define HOR(w)     (w)
#define HOR_NEG(w) (-(int32_t)(w))
#define VER(h)     (h)
#define VER_NEG(h) (-(int32_t)(h))
#define OPA_T      ((int32_t)LV_OPA_TRANSP)
#define OPA_C      ((int32_t)LV_OPA_COVER)

static bool pm_get_anim_attr(load_anim_t type, lv_coord_t hor, lv_coord_t ver,
                             pm_anim_attr_t *out_attr)
{
    memset(out_attr, 0, sizeof(*out_attr));

    switch (type) {
    case LOAD_ANIM_OVER_LEFT:
        out_attr->is_slide         = true;
        out_attr->is_hor           = true;
        out_attr->push_enter_start = HOR(hor);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = 0;
        out_attr->pop_enter_start  = 0;
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = HOR(hor);
        return true;

    case LOAD_ANIM_OVER_RIGHT:
        out_attr->is_slide         = true;
        out_attr->is_hor           = true;
        out_attr->push_enter_start = HOR_NEG(hor);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = 0;
        out_attr->pop_enter_start  = 0;
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = HOR_NEG(hor);
        return true;

    case LOAD_ANIM_OVER_TOP:
        out_attr->is_slide         = true;
        out_attr->is_vert          = true;
        out_attr->push_enter_start = VER(ver);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = 0;
        out_attr->pop_enter_start  = 0;
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = VER(ver);
        return true;

    case LOAD_ANIM_OVER_BOTTOM:
        out_attr->is_slide         = true;
        out_attr->is_vert          = true;
        out_attr->push_enter_start = VER_NEG(ver);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = 0;
        out_attr->pop_enter_start  = 0;
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = VER_NEG(ver);
        return true;

    case LOAD_ANIM_MOVE_LEFT:
        out_attr->is_slide         = true;
        out_attr->is_hor           = true;
        out_attr->push_enter_start = HOR(hor);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = HOR_NEG(hor);
        out_attr->pop_enter_start  = HOR_NEG(hor);
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = HOR(hor);
        return true;

    case LOAD_ANIM_MOVE_RIGHT:
        out_attr->is_slide         = true;
        out_attr->is_hor           = true;
        out_attr->push_enter_start = HOR_NEG(hor);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = HOR(hor);
        out_attr->pop_enter_start  = HOR(hor);
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = HOR_NEG(hor);
        return true;

    case LOAD_ANIM_MOVE_TOP:
        out_attr->is_slide         = true;
        out_attr->is_vert          = true;
        out_attr->push_enter_start = VER(ver);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = VER_NEG(ver);
        out_attr->pop_enter_start  = VER_NEG(ver);
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = VER(ver);
        return true;

    case LOAD_ANIM_MOVE_BOTTOM:
        out_attr->is_slide         = true;
        out_attr->is_vert          = true;
        out_attr->push_enter_start = VER_NEG(ver);
        out_attr->push_enter_end   = 0;
        out_attr->push_exit_start  = 0;
        out_attr->push_exit_end    = VER(ver);
        out_attr->pop_enter_start  = VER(ver);
        out_attr->pop_enter_end    = 0;
        out_attr->pop_exit_start   = 0;
        out_attr->pop_exit_end     = VER_NEG(ver);
        return true;

    case LOAD_ANIM_FADE_ON:
        out_attr->is_slide         = false;
        out_attr->push_enter_start = OPA_T;
        out_attr->push_enter_end   = OPA_C;
        out_attr->push_exit_start  = OPA_C;
        out_attr->push_exit_end    = OPA_C;
        out_attr->pop_enter_start  = OPA_C;
        out_attr->pop_enter_end    = OPA_C;
        out_attr->pop_exit_start   = OPA_C;
        out_attr->pop_exit_end     = OPA_T;
        return true;

    case LOAD_ANIM_FADE:
        out_attr->is_slide         = false;
        out_attr->push_enter_start = OPA_T;
        out_attr->push_enter_end   = OPA_C;
        out_attr->push_exit_start  = OPA_C;
        out_attr->push_exit_end    = OPA_T;
        out_attr->pop_enter_start  = OPA_C;
        out_attr->pop_enter_end    = OPA_T;
        out_attr->pop_exit_start   = OPA_T;
        out_attr->pop_exit_end     = OPA_C;
        return true;

    case LOAD_ANIM_NONE:
        return true; /* all zeros = no animation */

    default:
        LOG_E(TAG, "Unknown animation type %d", type);
        return false;
    }
}

static void pm_set_x(void *var, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)var, v);
}

static void pm_set_y(void *var, int32_t v)
{
    lv_obj_set_y((lv_obj_t *)var, v);
}

static void pm_set_opa(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
}

static void on_anim_finish(lv_anim_t *a)
{
    page_t *page       = (page_t *)lv_anim_get_user_data(a);
    page_manager_t *pm = page->manager;

    LOG_I(TAG, "Page(%s) anim done", page->name);

    page->priv.anim.is_busy = false;
    if (pm->busy_count > 0) {
        pm->busy_count--;
    }

    /* Advance to the appropriate next state */
    if (page->priv.anim.is_entering) {
        page->priv.state = PAGE_STATE_DID_APPEAR;
    } else {
        page->priv.state = PAGE_STATE_DID_DISAPPEAR;
    }
    pm_state_update(pm, page);

    /* Check if the whole switch is finished */
    if (pm->busy_count == 0) {
        pm->is_switch_req = false;
        LOG_I(TAG, "---- Page switch finished ----");
    }
}

/* Skip animation and advance the page directly to the state the animation
 * would have reached; used for NONE/unknown/zero-distance animations. */
static void pm_anim_skip(page_t *page, page_manager_t *pm, bool clear_switch)
{
    if (page->priv.anim.is_entering) {
        page->priv.state = PAGE_STATE_DID_APPEAR;
    } else {
        page->priv.state = PAGE_STATE_DID_DISAPPEAR;
    }
    pm_state_update(pm, page);
    if (clear_switch) {
        pm->is_switch_req = false;
    }
}

static void pm_anim_pick_values(const pm_anim_attr_t *attr, bool is_push, bool page_enters,
                                int32_t *out_start, int32_t *out_end)
{
    if (is_push) {
        *out_start = page_enters ? attr->push_enter_start : attr->push_exit_start;
        *out_end   = page_enters ? attr->push_enter_end : attr->push_exit_end;
    } else {
        *out_start = page_enters ? attr->pop_enter_start : attr->pop_exit_start;
        *out_end   = page_enters ? attr->pop_enter_end : attr->pop_exit_end;
    }
}

static int32_t abs_i32(int32_t v)
{
    return v < 0 ? -v : v;
}

/* Shorten the duration proportionally when a drag-to-pop starts part way. */
static uint16_t pm_anim_scaled_time(uint16_t full_time, int32_t full_dist, int32_t start_val,
                                    int32_t end_val)
{
    const int32_t rem_dist = end_val - start_val;
    const int32_t full     = abs_i32(full_dist);
    const int32_t rem      = abs_i32(rem_dist);
    if (full == 0 || rem >= full) {
        return full_time;
    }
    const uint32_t scaled = (uint32_t)(((uint64_t)full_time * (uint32_t)rem) / (uint32_t)full);
    return scaled > 0 ? (uint16_t)scaled : PM_ANIM_TIME_MIN;
}

void pm_anim_start(page_t *page)
{
    page_manager_t *pm = page->manager;
    load_anim_t atype  = page_anim_type(page);

    if (atype == LOAD_ANIM_NONE) {
        pm_anim_skip(page, pm, true);
        LOG_I(TAG, "---- Page switch finished (no anim) ----");
        return;
    }

    lv_display_t *disp = lv_display_get_default();
    lv_coord_t w       = lv_display_get_horizontal_resolution(disp);
    lv_coord_t h       = lv_display_get_vertical_resolution(disp);

    pm_anim_attr_t attr;
    if (!pm_get_anim_attr(atype, w, h, &attr)) {
        pm_anim_skip(page, pm, true);
        LOG_W(TAG, "Unknown anim type %d, switch cleared", atype);
        return;
    }

    const bool is_push     = pm->is_entering;
    const bool page_enters = page->priv.anim.is_entering;
    int32_t start_val      = 0;
    int32_t end_val        = 0;
    pm_anim_pick_values(&attr, is_push, page_enters, &start_val, &end_val);

    /* If this is a pop-exit triggered by drag, start from the drag position
     * instead of snapping back to the animation's default start. */
    const int32_t orig_start = start_val;
    if (!page_enters && !is_push && page->priv.drag.exit_pos != 0) {
        start_val                = page->priv.drag.exit_pos;
        page->priv.drag.exit_pos = 0; /* consume */
    }

    if (start_val == end_val) {
        pm_anim_skip(page, pm, false);
        return;
    }

    lv_anim_exec_xcb_t setter;
    if (attr.is_slide) {
        setter = attr.is_hor ? pm_set_x : pm_set_y;
    } else {
        setter = pm_set_opa;
    }

    /* Set initial position before starting the animation so the first frame
     * does not flash at the previous position. */
    setter(page->root, start_val);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, page->root);
    lv_anim_set_exec_cb(&a, setter);
    lv_anim_set_values(&a, start_val, end_val);
    lv_anim_set_time(
        &a, pm_anim_scaled_time(page_anim_time(page), end_val - orig_start, start_val, end_val));
    lv_anim_set_path_cb(&a, page_anim_path(page));
    lv_anim_set_ready_cb(&a, on_anim_finish);
    lv_anim_set_user_data(&a, page);

    /* Mark busy BEFORE starting the animation.  If LVGL fires the ready
     * callback synchronously, the callback will decrement busy_count and we
     * must not re-increment it afterwards. */
    page->priv.anim.is_busy = true;
    pm->busy_count++;

    lv_anim_start(&a);
}
