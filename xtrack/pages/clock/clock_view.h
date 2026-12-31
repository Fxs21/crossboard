/**
 * @file  clock_view.h
 * @brief Clock page view -- swappable clock face themes and swipe gestures
 */
#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

#include "clock_theme.h"
#include "hal/hal_clock.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct clock_view_t clock_view_t;

typedef enum {
    CLOCK_VIEW_GESTURE_LEFT,  /**< Finger moved left: next theme */
    CLOCK_VIEW_GESTURE_RIGHT, /**< Finger moved right: previous theme */
    CLOCK_VIEW_GESTURE_UP,    /**< Finger moved up: return to previous page */
} clock_view_gesture_t;

typedef void (*clock_view_gesture_cb_t)(void *user_ctx, clock_view_gesture_t gesture);

struct clock_view_t {
    lv_obj_t *root;
    lv_obj_t *theme_root;
    lv_obj_t *gesture_layer;
    const clock_theme_t *theme;
    int theme_index;
    clock_view_gesture_cb_t on_gesture;
    void *user_ctx;

    struct {
        bool press_valid;
        lv_point_t press_point;
        lv_point_t last_point;
        uint32_t press_tick;
        uint32_t last_move_tick;
    } gesture;

    hal_clock_info_t last_clock;
    bool has_time;
    bool theme_applied;
};

/** Create the clock view, gesture layer and default mechanical theme. */
void clock_view_create(clock_view_t *view, lv_obj_t *root, clock_view_gesture_cb_t on_gesture,
                       void *user_ctx);

/** Update the active theme when one of the visible clock fields changed. */
void clock_view_set_time(clock_view_t *view, const hal_clock_info_t *clock);

/** Advance per-frame animations (number flow, dot pulse). */
void clock_view_tick(clock_view_t *view, uint32_t now_ms);

/** Select a theme by index (wraps) and return the new index. */
int clock_view_set_theme(clock_view_t *view, int index);

/** Select the next/previous theme (wraps) and return the new index. */
int clock_view_next_theme(clock_view_t *view);
int clock_view_prev_theme(clock_view_t *view);

/** Number of available themes. */
int clock_view_theme_count(void);

/** Name of the active theme, or an empty string. */
const char *clock_view_theme_name(const clock_view_t *view);

/** Reset view bookkeeping (LVGL widgets are owned by the page root). */
void clock_view_delete(clock_view_t *view);

#ifdef __cplusplus
}
#endif
