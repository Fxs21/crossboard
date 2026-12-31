/**
 * @file  clock_view.c
 * @brief Clock page view -- theme switching and swipe gesture handling
 *
 * Themes are adapted from the eight watch faces in the upstream esp-clock
 * project (Queqiongtao/esp32-firmware-collection, esp32s3/clock). The clock
 * view owns no persistent widgets itself: the active theme root and the
 * transparent gesture layer are children of the page root.
 */
#include "clock_view.h"

#include <stdlib.h>
#include <string.h>

#include "clock_themes.h"

#define CLOCK_SIZE             466
#define DEFAULT_THEME_INDEX    2 /* analog, preserving the previous clock page */
#define GESTURE_SWIPE_MIN_PX   60
#define GESTURE_FLICK_MIN_PX   45
#define GESTURE_FLICK_MAX_MS   350u
#define GESTURE_RECENT_MOVE_MS 100u
#define GESTURE_AXIS_RATIO     1.8f

static const clock_theme_t *const s_themes[] = {
    &g_clock_theme_minimal,        &g_clock_theme_segment,    &g_clock_theme_analog,
    &g_clock_theme_m5_classic,     &g_clock_theme_m5_simple,  &g_clock_theme_m5_big_number,
    &g_clock_theme_m5_number_flow, &g_clock_theme_dot_matrix,
};

#define CLOCK_THEME_COUNT ((int)(sizeof(s_themes) / sizeof(s_themes[0])))

static int weekday_sunday0(uint16_t year, uint8_t month, uint8_t day)
{
    static const int offsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint32_t y                   = year;
    if (month < 3) {
        y -= 1;
    }
    return (int)((y + y / 4 - y / 100 + y / 400 + (uint32_t)offsets[month - 1] + day) % 7u);
}

static bool clock_fields_equal(const hal_clock_info_t *a, const hal_clock_info_t *b)
{
    return a->valid == b->valid && a->year == b->year && a->month == b->month && a->day == b->day &&
           a->hour == b->hour && a->minute == b->minute && a->second == b->second;
}

static void apply_clock_to_theme(clock_view_t *view)
{
    if (view == NULL || view->theme == NULL || view->theme->update == NULL) {
        return;
    }
    if (!view->last_clock.valid) {
        view->theme_applied = false;
        return;
    }

    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = (int)view->last_clock.year - 1900;
    tm.tm_mon  = (int)view->last_clock.month - 1;
    tm.tm_mday = view->last_clock.day;
    tm.tm_hour = view->last_clock.hour;
    tm.tm_min  = view->last_clock.minute;
    tm.tm_sec  = view->last_clock.second;
    tm.tm_wday =
        weekday_sunday0(view->last_clock.year, view->last_clock.month, view->last_clock.day);
    tm.tm_isdst = -1;

    view->theme->update(&tm);
    view->theme_applied = true;
}

static void on_gesture_event(lv_event_t *event)
{
    clock_view_t *view = lv_event_get_user_data(event);
    if (view == NULL) {
        return;
    }
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *indev          = lv_indev_active();
    if (indev == NULL) {
        indev = lv_event_get_indev(event);
    }
    if (indev == NULL) {
        view->gesture.press_valid = false;
        return;
    }

    lv_point_t point;
    lv_indev_get_point(indev, &point);
    const uint32_t now = lv_tick_get();

    if (code == LV_EVENT_PRESSED) {
        view->gesture.press_valid    = true;
        view->gesture.press_point    = point;
        view->gesture.last_point     = point;
        view->gesture.press_tick     = now;
        view->gesture.last_move_tick = now;
        return;
    }

    if (code == LV_EVENT_PRESSING) {
        if (view->gesture.press_valid &&
            (point.x != view->gesture.last_point.x || point.y != view->gesture.last_point.y)) {
            view->gesture.last_point     = point;
            view->gesture.last_move_tick = now;
        }
        return;
    }

    if (code == LV_EVENT_PRESS_LOST) {
        view->gesture.press_valid = false;
        return;
    }

    if (code != LV_EVENT_RELEASED || !view->gesture.press_valid) {
        return;
    }
    view->gesture.press_valid = false;

    const int32_t dx          = point.x - view->gesture.press_point.x;
    const int32_t dy          = point.y - view->gesture.press_point.y;
    const int32_t adx         = dx < 0 ? -dx : dx;
    const int32_t ady         = dy < 0 ? -dy : dy;
    const int32_t max_delta   = adx > ady ? adx : ady;
    const uint32_t duration   = (uint32_t)(now - view->gesture.press_tick);
    const uint32_t since_move = (uint32_t)(now - view->gesture.last_move_tick);
    const bool recent_move    = since_move <= GESTURE_RECENT_MOVE_MS;
    const bool regular        = max_delta >= GESTURE_SWIPE_MIN_PX;
    const bool flick =
        max_delta >= GESTURE_FLICK_MIN_PX && duration <= GESTURE_FLICK_MAX_MS && recent_move;
    if (!regular && !flick) {
        return;
    }

    if ((float)adx > (float)ady * GESTURE_AXIS_RATIO) {
        if (view->on_gesture != NULL) {
            view->on_gesture(view->user_ctx,
                             dx < 0 ? CLOCK_VIEW_GESTURE_LEFT : CLOCK_VIEW_GESTURE_RIGHT);
        }
    } else if ((float)ady > (float)adx * GESTURE_AXIS_RATIO && dy < 0) {
        if (view->on_gesture != NULL) {
            view->on_gesture(view->user_ctx, CLOCK_VIEW_GESTURE_UP);
        }
    }
}

static void create_gesture_layer(clock_view_t *view)
{
    lv_obj_t *layer = lv_obj_create(view->root);
    lv_obj_remove_style_all(layer);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(layer, CLOCK_SIZE, CLOCK_SIZE);
    lv_obj_center(layer);
    lv_obj_set_style_bg_opa(layer, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(layer, on_gesture_event, LV_EVENT_PRESSED, view);
    lv_obj_add_event_cb(layer, on_gesture_event, LV_EVENT_PRESSING, view);
    lv_obj_add_event_cb(layer, on_gesture_event, LV_EVENT_PRESS_LOST, view);
    lv_obj_add_event_cb(layer, on_gesture_event, LV_EVENT_RELEASED, view);
    view->gesture_layer       = layer;
    view->gesture.press_valid = false;
}

int clock_view_theme_count(void)
{
    return CLOCK_THEME_COUNT;
}

int clock_view_set_theme(clock_view_t *view, int index)
{
    if (view == NULL || view->root == NULL) {
        return -1;
    }
    const int count = CLOCK_THEME_COUNT;
    index %= count;
    if (index < 0) {
        index += count;
    }

    if (view->theme_root != NULL) {
        lv_obj_delete(view->theme_root);
        view->theme_root = NULL;
    }
    view->theme         = NULL;
    view->theme_applied = false;

    const clock_theme_t *theme = s_themes[index];
    lv_obj_t *theme_root       = theme->create(view->root);
    if (theme_root == NULL) {
        return -1;
    }
    view->theme       = theme;
    view->theme_root  = theme_root;
    view->theme_index = index;

    if (view->gesture_layer != NULL) {
        lv_obj_move_foreground(view->gesture_layer);
    }
    if (view->has_time) {
        apply_clock_to_theme(view);
    }
    return index;
}

int clock_view_next_theme(clock_view_t *view)
{
    if (view == NULL) {
        return -1;
    }
    return clock_view_set_theme(view, view->theme_index + 1);
}

int clock_view_prev_theme(clock_view_t *view)
{
    if (view == NULL) {
        return -1;
    }
    return clock_view_set_theme(view, view->theme_index - 1);
}

const char *clock_view_theme_name(const clock_view_t *view)
{
    if (view == NULL || view->theme == NULL || view->theme->name == NULL) {
        return "";
    }
    return view->theme->name;
}

void clock_view_create(clock_view_t *view, lv_obj_t *root, clock_view_gesture_cb_t on_gesture,
                       void *user_ctx)
{
    if (view == NULL || root == NULL) {
        return;
    }
    memset(view, 0, sizeof(*view));
    view->root        = root;
    view->on_gesture  = on_gesture;
    view->user_ctx    = user_ctx;
    view->theme_index = 0;

    lv_obj_set_style_bg_color(root, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    create_gesture_layer(view);
    clock_view_set_theme(view, DEFAULT_THEME_INDEX);
}

void clock_view_set_time(clock_view_t *view, const hal_clock_info_t *clock)
{
    if (view == NULL || clock == NULL) {
        return;
    }
    const bool same  = view->has_time && clock_fields_equal(&view->last_clock, clock);
    view->last_clock = *clock;
    view->has_time   = true;
    if (same && view->theme_applied) {
        return;
    }
    if (!clock->valid) {
        view->theme_applied = false;
        return;
    }
    apply_clock_to_theme(view);
}

void clock_view_tick(clock_view_t *view, uint32_t now_ms)
{
    if (view == NULL || view->theme == NULL || view->theme->tick == NULL) {
        return;
    }
    view->theme->tick(now_ms);
}

void clock_view_delete(clock_view_t *view)
{
    if (view == NULL) {
        return;
    }
    memset(view, 0, sizeof(*view));
}
