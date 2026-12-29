#include "livemap_view.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_proc/dp_track.h"
#include "hal/hal_display.h"
#include "hal/hal_map.h"
#include "log.h"
#include "livemap_view_internal.h"
#include "map_coord.h"

#define MAP_TILE_SIZE               256
#define MAP_TILE_BYTES_PER_PIXEL    2
#define MAP_TILE_STRIDE             (MAP_TILE_SIZE * MAP_TILE_BYTES_PER_PIXEL)
#define MAP_FRAME_POLL_MS           20
#define MAP_VIEWPORT_EXTRA_TILES    2
#define MAP_GRID_OVERFLOW_FALLBACK  3
#define TRACK_SIMPLIFY_TOLERANCE_PX 0.75
#define TRACK_MIN_POINTS            2
#define FOLLOW_DEADZONE_PERCENT     30
#define PERCENT_MAX                 100
#define COURSE_DEG_PER_TENTH_DEG    10.0f
#define VIEW_WIDTH_CENTER_DIV       2

static void render_track(livemap_view_t *view);

static int32_t tile_origin_for_pixel(int32_t pixel, int32_t viewport_half)
{
    const int32_t value = pixel - viewport_half;
    int32_t remainder   = value % MAP_TILE_SIZE;
    if (remainder < 0) {
        remainder += MAP_TILE_SIZE;
    }
    return value - remainder;
}

static void loading_visible(livemap_view_t *view, bool visible)
{
    view->map.req_pending = visible;
    if (view->map.spinner != NULL) {
        if (visible) {
            lv_obj_clear_flag(view->map.spinner, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(view->map.spinner);
        } else {
            lv_obj_add_flag(view->map.spinner, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void frame_dsc_update(livemap_view_t *view)
{
    const uint8_t *pixels = view->map.frame.pixels;
    memset(&view->map.frame_dsc, 0, sizeof(view->map.frame_dsc));
    view->map.frame_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
    view->map.frame_dsc.header.cf     = LV_COLOR_FORMAT_RGB565;
    view->map.frame_dsc.header.flags  = 0;
    view->map.frame_dsc.header.w      = (uint32_t)view->map.cols * MAP_TILE_SIZE;
    view->map.frame_dsc.header.h      = (uint32_t)view->map.rows * MAP_TILE_SIZE;
    view->map.frame_dsc.header.stride = (uint32_t)view->map.cols * MAP_TILE_STRIDE;
    view->map.frame_dsc.data_size =
        view->map.frame_dsc.header.stride * view->map.frame_dsc.header.h;
    view->map.frame_dsc.data = pixels;
}

static void frame_apply(livemap_view_t *view, const map_frame_t *frame)
{
    view->map.frame       = *frame;
    view->map.frame_valid = true;
    frame_dsc_update(view);
    lv_image_set_src(view->map.frame_img, &view->map.frame_dsc);
    render_track(view);
}

/* Track rendering: convert stored points to the displayed frame's pixel space,
 * simplify for display, then copy into the LVGL line buffer. */
static bool track_simplify(const livemap_view_t *view, const track_store_t *store,
                           track_simplifier_t *out_simplifier)
{
    const size_t raw_count    = track_store_count(store);
    const int32_t origin_x    = view->map.frame.origin_x;
    const int32_t origin_y    = view->map.frame.origin_y;
    const int shift           = TRACK_STORE_LEVEL - view->map.frame.level;
    track_point_t *simplified = view->track_simplified;

    track_simplifier_init(out_simplifier, simplified, raw_count, TRACK_SIMPLIFY_TOLERANCE_PX);
    for (size_t i = 0; i < raw_count; i++) {
        track_store_point_t point;
        if (!track_store_at(store, i, &point)) {
            continue;
        }
        const int32_t map_x = shift > 0 ? point.x >> shift : point.x;
        const int32_t map_y = shift > 0 ? point.y >> shift : point.y;
        track_simplifier_push(out_simplifier, (double)(map_x - origin_x),
                              (double)(map_y - origin_y));
    }
    track_simplifier_flush(out_simplifier);
    return out_simplifier->count >= TRACK_MIN_POINTS;
}

static bool track_points_reserve(livemap_view_t *view, size_t raw_count)
{
    if (raw_count <= view->track_simplified_capacity) {
        return true;
    }
    track_point_t *simplified = realloc(view->track_simplified, raw_count * sizeof(*simplified));
    if (simplified == NULL) {
        return false;
    }
    view->track_simplified          = simplified;
    view->track_simplified_capacity = raw_count;
    return true;
}

static bool track_lv_points_reserve(livemap_view_t *view, size_t count)
{
    if (count <= view->track_point_capacity) {
        return true;
    }
    lv_point_precise_t *points = realloc(view->track_points, count * sizeof(*points));
    if (points == NULL) {
        return false;
    }
    view->track_points         = points;
    view->track_point_capacity = count;
    return true;
}

static void render_track(livemap_view_t *view)
{
    if (view->map.line_track == NULL || !view->map.frame_valid) {
        return;
    }

    const track_store_t *store = dp_track_get_store();
    const int32_t origin_x     = view->map.frame.origin_x;
    const int32_t origin_y     = view->map.frame.origin_y;

    if (view->track_cache_valid && view->track_version == store->version &&
        view->track_level == view->map.frame.level && view->track_origin_x == origin_x &&
        view->track_origin_y == origin_y) {
        return;
    }

    view->track_version     = store->version;
    view->track_level       = view->map.frame.level;
    view->track_origin_x    = origin_x;
    view->track_origin_y    = origin_y;
    view->track_cache_valid = true;

    const size_t raw_count  = track_store_count(store);
    view->track_point_count = 0;
    if (raw_count < TRACK_MIN_POINTS || !track_points_reserve(view, raw_count)) {
        lv_line_set_points(view->map.line_track, NULL, 0);
        return;
    }

    track_simplifier_t simplifier;
    if (!track_simplify(view, store, &simplifier) ||
        !track_lv_points_reserve(view, simplifier.count)) {
        lv_line_set_points(view->map.line_track, NULL, 0);
        return;
    }

    for (size_t i = 0; i < simplifier.count; i++) {
        view->track_points[i].x = (lv_value_precise_t)view->track_simplified[i].x;
        view->track_points[i].y = (lv_value_precise_t)view->track_simplified[i].y;
    }
    view->track_point_count = simplifier.count;
    lv_line_set_points(view->map.line_track, view->track_points, (uint32_t)view->track_point_count);
}

static void anchor_set_to_current(livemap_view_t *view)
{
    view->map.anchor_x         = view->map.pixel_x;
    view->map.anchor_y         = view->map.pixel_y;
    view->map.anchor_latitude  = view->map.last_latitude;
    view->map.anchor_longitude = view->map.last_longitude;
    view->map.anchor_valid     = true;
}

/*
 * Displayed frame coordinates can lag behind the requested level while a new
 * frame is being decoded; the arrow and canvas must use the displayed frame's
 * level or the old picture would jump out of the viewport.
 */
static void displayed_pixel(const livemap_view_t *view, double latitude, double longitude,
                            int32_t *out_x, int32_t *out_y)
{
    if (!view->map.frame_valid) {
        *out_x = view->map.pixel_x;
        *out_y = view->map.pixel_y;
        return;
    }
    map_coord_to_pixel(latitude, longitude, view->map.frame.level, view->map.wgs84, out_x, out_y);
}

static void arrow_position_update(livemap_view_t *view)
{
    if (view->map.img_arrow == NULL || !view->map.anchor_valid) {
        return;
    }
    int32_t arrow_px  = 0;
    int32_t arrow_py  = 0;
    int32_t anchor_px = 0;
    int32_t anchor_py = 0;
    displayed_pixel(view, view->map.last_latitude, view->map.last_longitude, &arrow_px, &arrow_py);
    displayed_pixel(view, view->map.anchor_latitude, view->map.anchor_longitude, &anchor_px,
                    &anchor_py);
    lv_obj_align(view->map.img_arrow, LV_ALIGN_CENTER, arrow_px - anchor_px, arrow_py - anchor_py);
}

static void canvas_position_update(livemap_view_t *view)
{
    if (!view->map.frame_valid || !view->map.anchor_valid) {
        return;
    }
    int32_t anchor_px = 0;
    int32_t anchor_py = 0;
    displayed_pixel(view, view->map.anchor_latitude, view->map.anchor_longitude, &anchor_px,
                    &anchor_py);
    const int32_t origin_x = view->map.frame.origin_x;
    const int32_t origin_y = view->map.frame.origin_y;
    const int32_t width    = lv_obj_get_width(view->map.cont);
    const int32_t height   = lv_obj_get_height(view->map.cont);
    lv_obj_set_pos(view->map.canvas, width / VIEW_WIDTH_CENTER_DIV - (anchor_px - origin_x),
                   height / VIEW_WIDTH_CENTER_DIV - (anchor_py - origin_y));
}

static void frame_request_if_needed(livemap_view_t *view)
{
    if (view->map.loader == NULL || !view->map.have_pixel) {
        return;
    }
    const int32_t width  = lv_obj_get_width(view->map.cont);
    const int32_t height = lv_obj_get_height(view->map.cont);
    const int32_t origin_x =
        tile_origin_for_pixel(view->map.anchor_x, width / VIEW_WIDTH_CENTER_DIV);
    const int32_t origin_y =
        tile_origin_for_pixel(view->map.anchor_y, height / VIEW_WIDTH_CENTER_DIV);

    if (view->map.req_valid && view->map.req_level == view->map.level &&
        view->map.req_origin_x == origin_x && view->map.req_origin_y == origin_y) {
        return;
    }

    view->map.req_level    = view->map.level;
    view->map.req_origin_x = origin_x;
    view->map.req_origin_y = origin_y;
    view->map.req_valid    = true;
    loading_visible(view, true);
    map_frame_loader_request(view->map.loader, view->map.level, origin_x, origin_y);
}

static void on_frame_poll(lv_timer_t *timer)
{
    livemap_view_t *view = lv_timer_get_user_data(timer);
    if (view->map.loader == NULL) {
        return;
    }

    map_frame_t frame;
    if (map_frame_loader_take(view->map.loader, &frame)) {
        frame_apply(view, &frame);
        canvas_position_update(view);
        arrow_position_update(view);
    }
    if (!map_frame_loader_pending(view->map.loader)) {
        loading_visible(view, false);
    }
    /* If the viewport moved while a frame was pending, make sure the latest
     * grid eventually gets requested even if GPS updates stopped. */
    frame_request_if_needed(view);
}

static void map_position_update(livemap_view_t *view)
{
    canvas_position_update(view);
    frame_request_if_needed(view);
}

static void zoom_controls_update(livemap_view_t *view)
{
    const int level = view->controls.pending_level;
    lv_label_set_text_fmt(view->controls.zoom_label, "%d", level);

    const bool can_zoom_in  = level < LIVEMAP_LEVEL_MAX;
    const bool can_zoom_out = level > LIVEMAP_LEVEL_MIN;
    if (can_zoom_in) {
        lv_obj_clear_state(view->controls.zoom_in_btn, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(view->controls.zoom_in_btn, LV_STATE_DISABLED);
    }
    if (can_zoom_out) {
        lv_obj_clear_state(view->controls.zoom_out_btn, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(view->controls.zoom_out_btn, LV_STATE_DISABLED);
    }
    lv_obj_set_style_text_opa(view->controls.zoom_in_label, can_zoom_in ? LV_OPA_COVER : LV_OPA_40,
                              0);
    lv_obj_set_style_text_opa(view->controls.zoom_out_label,
                              can_zoom_out ? LV_OPA_COVER : LV_OPA_40, 0);
}

static void zoom_apply(livemap_view_t *view, int level)
{
    if (level < LIVEMAP_LEVEL_MIN) {
        level = LIVEMAP_LEVEL_MIN;
    } else if (level > LIVEMAP_LEVEL_MAX) {
        level = LIVEMAP_LEVEL_MAX;
    }
    if (view->map.level == level) {
        return;
    }

    view->map.level = level;

    if (view->map.has_position) {
        map_coord_to_pixel(view->map.last_latitude, view->map.last_longitude, level,
                           view->map.wgs84, &view->map.pixel_x, &view->map.pixel_y);
        view->map.have_pixel = true;
        if (view->map.anchor_valid) {
            map_coord_to_pixel(view->map.anchor_latitude, view->map.anchor_longitude, level,
                               view->map.wgs84, &view->map.anchor_x, &view->map.anchor_y);
        } else {
            anchor_set_to_current(view);
        }
        arrow_position_update(view);
        /* Invalidate the dedup key so the loader is asked for the new level. */
        view->map.req_valid = false;
        map_position_update(view);
    }
    zoom_controls_update(view);
}

static void on_zoom_timer(lv_timer_t *timer)
{
    livemap_view_t *view = lv_timer_get_user_data(timer);
    zoom_apply(view, view->controls.pending_level);
}

static void zoom_request(livemap_view_t *view, int delta)
{
    int target = view->controls.pending_level + delta;
    if (target < LIVEMAP_LEVEL_MIN || target > LIVEMAP_LEVEL_MAX) {
        return;
    }

    view->controls.pending_level = target;
    zoom_controls_update(view);
    if (view->controls.zoom_timer == NULL) {
        zoom_apply(view, target);
        return;
    }

    lv_timer_reset(view->controls.zoom_timer);
    lv_timer_set_repeat_count(view->controls.zoom_timer, 1);
    lv_timer_resume(view->controls.zoom_timer);
}

static void on_zoom_in_click(lv_event_t *event)
{
    livemap_view_t *view = lv_event_get_user_data(event);
    zoom_request(view, 1);
}

static void on_zoom_out_click(lv_event_t *event)
{
    livemap_view_t *view = lv_event_get_user_data(event);
    zoom_request(view, -1);
}

static void on_level_box_key(lv_event_t *event)
{
    livemap_view_t *view = lv_event_get_user_data(event);
    const uint32_t key   = lv_event_get_key(event);

    /*
     * The SDL wheel arrives as an encoder: wheel up produces LV_KEY_LEFT and
     * wheel down produces LV_KEY_RIGHT.  Map convention is wheel up = zoom in.
     */
    if (key == LV_KEY_LEFT || key == LV_KEY_UP) {
        zoom_request(view, 1);
    } else if (key == LV_KEY_RIGHT || key == LV_KEY_DOWN) {
        zoom_request(view, -1);
    }
}

static void geometry_setup(livemap_view_t *view, const hal_display_info_t *display)
{
    /* Viewport -> tile grid: an axis can span floor((extent-1)/256)+2 tiles. */
    view->map.cols =
        (display->width > 0 ? (int)(display->width - 1) / MAP_TILE_SIZE + MAP_VIEWPORT_EXTRA_TILES
                            : 0);
    view->map.rows =
        (display->height > 0 ? (int)(display->height - 1) / MAP_TILE_SIZE + MAP_VIEWPORT_EXTRA_TILES
                             : 0);
    if (view->map.cols <= 0 || view->map.rows <= 0) {
        view->map.cols = MAP_GRID_OVERFLOW_FALLBACK;
        view->map.rows = MAP_GRID_OVERFLOW_FALLBACK;
    }
    view->map.canvas_w = view->map.cols * MAP_TILE_SIZE;
    view->map.canvas_h = view->map.rows * MAP_TILE_SIZE;
}

static void create_timers(livemap_view_t *view)
{
    view->controls.zoom_timer = lv_timer_create(on_zoom_timer, LIVEMAP_ZOOM_DEBOUNCE_MS, view);
    if (view->controls.zoom_timer != NULL) {
        lv_timer_set_auto_delete(view->controls.zoom_timer, false);
        lv_timer_set_repeat_count(view->controls.zoom_timer, 1);
        lv_timer_pause(view->controls.zoom_timer);
    }
    view->map.poll_timer = lv_timer_create(on_frame_poll, MAP_FRAME_POLL_MS, view);
}

static void delete_timers(livemap_view_t *view)
{
    if (view->map.poll_timer != NULL) {
        lv_timer_delete(view->map.poll_timer);
        view->map.poll_timer = NULL;
    }
    if (view->controls.zoom_timer != NULL) {
        lv_timer_delete(view->controls.zoom_timer);
        view->controls.zoom_timer = NULL;
    }
}

void livemap_view_create(livemap_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));
    view->map.level              = LIVEMAP_LEVEL_DEFAULT;
    view->controls.pending_level = LIVEMAP_LEVEL_DEFAULT;

    lv_obj_set_style_bg_color(root, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    hal_map_info_t map_info;
    hal_map_get_info(&map_info);
    view->map.wgs84 = map_info.wgs84 != 0;

    hal_display_info_t display;
    hal_display_get_info(&display);

    geometry_setup(view, &display);
    view->map.loader = map_frame_loader_create(view->map.cols, view->map.rows);
    if (view->map.loader == NULL) {
        LOG_W("livemap", "map frame loader unavailable (%dx%d grid)", view->map.cols,
              view->map.rows);
    }

    livemap_view_widgets_create_map(view, root);
    livemap_view_widgets_create_loading(view, root, &display);
    livemap_view_widgets_create_hud(view, root, &display);
    livemap_view_widgets_create_zoom(view, root, &display);

    lv_obj_add_event_cb(view->controls.level_box, on_level_box_key, LV_EVENT_KEY, view);
    lv_obj_add_event_cb(view->controls.zoom_in_btn, on_zoom_in_click, LV_EVENT_CLICKED, view);
    lv_obj_add_event_cb(view->controls.zoom_out_btn, on_zoom_out_click, LV_EVENT_CLICKED, view);

    zoom_controls_update(view);
    create_timers(view);
}

void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course)
{
    lv_image_set_rotation(view->map.img_arrow, (int32_t)(course * COURSE_DEG_PER_TENTH_DEG));

    view->map.last_latitude  = latitude;
    view->map.last_longitude = longitude;
    view->map.has_position   = true;

    map_coord_to_pixel(latitude, longitude, view->map.level, view->map.wgs84, &view->map.pixel_x,
                       &view->map.pixel_y);
    view->map.have_pixel = true;

    if (!view->map.anchor_valid) {
        anchor_set_to_current(view);
        arrow_position_update(view);
        map_position_update(view);
        render_track(view);
        return;
    }

    /* Anchor stays fixed while the marker remains inside the deadzone; only the
     * arrow moves.  Once it leaves the deadzone the view recentres on it. */
    const int32_t width    = lv_obj_get_width(view->map.cont);
    const int32_t height   = lv_obj_get_height(view->map.cont);
    const int32_t half     = (width < height ? width : height) / VIEW_WIDTH_CENTER_DIV;
    const int32_t deadzone = half * FOLLOW_DEADZONE_PERCENT / PERCENT_MAX;
    const int32_t dx       = view->map.pixel_x - view->map.anchor_x;
    const int32_t dy       = view->map.pixel_y - view->map.anchor_y;
    if (dx * dx + dy * dy > deadzone * deadzone) {
        anchor_set_to_current(view);
        arrow_position_update(view);
        map_position_update(view);
    } else {
        arrow_position_update(view);
    }
    render_track(view);
}

void livemap_view_set_loading_visible(livemap_view_t *view, bool visible)
{
    loading_visible(view, visible);
    if (view->sport_info.label_info != NULL) {
        if (visible) {
            lv_obj_clear_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void delete_widgets(livemap_view_t *view)
{
    if (view->map.loader != NULL) {
        map_frame_loader_destroy(view->map.loader);
        view->map.loader = NULL;
    }
    if (view->map.spinner != NULL) {
        lv_obj_delete(view->map.spinner);
        view->map.spinner = NULL;
    }
    if (view->controls.zoom_cont != NULL) {
        lv_obj_delete(view->controls.zoom_cont);
    }
    if (view->sport_info.cont != NULL) {
        lv_obj_delete(view->sport_info.cont);
    }
    if (view->sport_info.label_info != NULL) {
        lv_obj_delete(view->sport_info.label_info);
    }
    lv_obj_delete(view->map.cont);
}

void livemap_view_delete(livemap_view_t *view)
{
    delete_timers(view);
    delete_widgets(view);
    free(view->track_simplified);
    free(view->track_points);
    lv_style_reset(&view->style_track);
    memset(view, 0, sizeof(*view));
}
