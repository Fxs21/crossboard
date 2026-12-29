#include "livemap_view.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_proc/dp_track.h"
#include "hal/hal_display.h"
#include "hal/hal_map.h"
#include "map_coord.h"
#include "resource_pool.h"

#define COLOR_ORANGE                lv_color_hex(0xff931e)
#define COLOR_INFO                  lv_color_hex(0x999999)
#define MAP_TILE_SIZE               256
#define MAP_FRAME_POLL_MS           20
#define HUD_BG_OPA                  LV_OPA_30
#define HUD_RADIUS                  16
#define HUD_BORDER_OPA              LV_OPA_20
#define HUD_PAD_HOR                 8
#define HUD_HEIGHT_ROUND            60
#define HUD_HEIGHT_RECT             48
#define HUD_BOTTOM_MARGIN_RECT      8
#define HUD_COLUMN_GAP_ROUND        6
#define HUD_COLUMN_GAP_RECT         4
#define HUD_DIVIDER_WIDTH           1
#define HUD_DIVIDER_HEIGHT_ROUND    24
#define HUD_DIVIDER_HEIGHT_RECT     20
#define ZOOM_BUTTON_SIZE            56
#define ZOOM_LEVEL_HEIGHT           28
#define ZOOM_BUTTON_RADIUS          16
#define HOME_BUTTON_SIZE            48
#define TRACK_SIMPLIFY_TOLERANCE_PX 0.75
#define FOLLOW_DEADZONE_PERCENT     30

static lv_obj_t *transparent_cont_create(lv_obj_t *parent)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_remove_style_all(cont);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(cont, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    return cont;
}

static lv_obj_t *image_label_create(lv_obj_t *parent, const char *image_name, bool round)
{
    lv_obj_t *row = transparent_cont_create(parent);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 5, 0);

    const lv_img_dsc_t *image = resource_pool_get_image(image_name);
    if (image != NULL) {
        lv_obj_t *image_obj = lv_img_create(row);
        lv_img_set_src(image_obj, image);
        lv_obj_set_style_image_recolor(image_obj, lv_color_white(), 0);
        lv_obj_set_style_image_recolor_opa(image_obj, LV_OPA_COVER, 0);
    }

    lv_obj_t *label = lv_label_create(row);
    lv_obj_set_style_text_font(
        label, resource_pool_get_font(round ? "bahnschrift_18" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_label_set_text(label, "--");
    return label;
}

static lv_obj_t *map_button_base_create(lv_obj_t *parent)
{
    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(button, ZOOM_BUTTON_SIZE, ZOOM_BUTTON_SIZE);
    lv_obj_set_style_bg_color(button, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_80, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_set_style_radius(button, ZOOM_BUTTON_RADIUS, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    return button;
}

static lv_obj_t *map_button_create(lv_obj_t *parent, const lv_font_t *font, const char *text,
                                   lv_obj_t **out_label)
{
    lv_obj_t *button = map_button_base_create(parent);

    lv_obj_t *label = lv_label_create(button);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_black(), 0);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    if (out_label != NULL) {
        *out_label = label;
    }
    return button;
}

static lv_obj_t *home_button_create(lv_obj_t *parent)
{
    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(button, HOME_BUTTON_SIZE, HOME_BUTTON_SIZE);
    lv_obj_set_style_bg_color(button, lv_color_white(), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_set_style_radius(button, 8, 0);

    lv_obj_t *label = lv_label_create(button);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_label_set_text(label, LV_SYMBOL_HOME);
    lv_obj_center(label);
    return button;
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
    if (raw_count < 2) {
        lv_line_set_points(view->map.line_track, NULL, 0);
        return;
    }

    if (raw_count > view->track_simplified_capacity) {
        track_point_t *simplified =
            realloc(view->track_simplified, raw_count * sizeof(*simplified));
        if (simplified == NULL) {
            return;
        }
        view->track_simplified          = simplified;
        view->track_simplified_capacity = raw_count;
    }

    track_simplifier_t simplifier;
    track_simplifier_init(&simplifier, view->track_simplified, raw_count,
                          TRACK_SIMPLIFY_TOLERANCE_PX);
    const int shift = TRACK_STORE_LEVEL - view->map.frame.level;
    for (size_t i = 0; i < raw_count; i++) {
        track_store_point_t point;
        if (!track_store_at(store, i, &point)) {
            continue;
        }
        const int32_t map_x = shift > 0 ? point.x >> shift : point.x;
        const int32_t map_y = shift > 0 ? point.y >> shift : point.y;
        track_simplifier_push(&simplifier, (double)(map_x - origin_x), (double)(map_y - origin_y));
    }
    track_simplifier_flush(&simplifier);

    if (simplifier.count < 2) {
        lv_line_set_points(view->map.line_track, NULL, 0);
        return;
    }

    if (simplifier.count > view->track_point_capacity) {
        lv_point_precise_t *points =
            realloc(view->track_points, simplifier.count * sizeof(*points));
        if (points == NULL) {
            return;
        }
        view->track_points         = points;
        view->track_point_capacity = simplifier.count;
    }

    for (size_t i = 0; i < simplifier.count; i++) {
        view->track_points[i].x = (lv_value_precise_t)view->track_simplified[i].x;
        view->track_points[i].y = (lv_value_precise_t)view->track_simplified[i].y;
    }
    view->track_point_count = simplifier.count;
    lv_line_set_points(view->map.line_track, view->track_points, (uint32_t)view->track_point_count);
}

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
    view->map.frame_dsc.header.stride = view->map.frame_dsc.header.w * 2;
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

static void anchor_set_to_current(livemap_view_t *view)
{
    view->map.anchor_x         = view->map.pixel_x;
    view->map.anchor_y         = view->map.pixel_y;
    view->map.anchor_latitude  = view->map.last_latitude;
    view->map.anchor_longitude = view->map.last_longitude;
    view->map.anchor_valid     = true;
}

static void arrow_position_update(livemap_view_t *view)
{
    if (view->map.img_arrow == NULL || !view->map.anchor_valid) {
        return;
    }
    int32_t arrow_px  = view->map.pixel_x;
    int32_t arrow_py  = view->map.pixel_y;
    int32_t anchor_px = view->map.anchor_x;
    int32_t anchor_py = view->map.anchor_y;
    if (view->map.frame_valid) {
        /* Align the arrow with the frame currently shown on screen. While a new
         * zoom level is being decoded the old frame is still displayed, so its
         * coordinates must be converted at the old frame's level. */
        map_coord_to_pixel(view->map.last_latitude, view->map.last_longitude, view->map.frame.level,
                           view->map.wgs84, &arrow_px, &arrow_py);
        map_coord_to_pixel(view->map.anchor_latitude, view->map.anchor_longitude,
                           view->map.frame.level, view->map.wgs84, &anchor_px, &anchor_py);
    }
    const int32_t dx = arrow_px - anchor_px;
    const int32_t dy = arrow_py - anchor_py;
    lv_obj_align(view->map.img_arrow, LV_ALIGN_CENTER, dx, dy);
}

static void canvas_position_update(livemap_view_t *view)
{
    if (!view->map.frame_valid || !view->map.anchor_valid) {
        return;
    }
    /* Position the canvas from the displayed frame's own level/grid origin
     * and the anchor converted to that same level.  While a new zoom level is
     * loading, the old frame keeps its old level coordinates; converting the
     * anchor at the target level here would shift the old canvas off screen
     * and expose the white page background. */
    int32_t anchor_px = view->map.anchor_x;
    int32_t anchor_py = view->map.anchor_y;
    map_coord_to_pixel(view->map.anchor_latitude, view->map.anchor_longitude, view->map.frame.level,
                       view->map.wgs84, &anchor_px, &anchor_py);
    const int32_t origin_x = view->map.frame.origin_x;
    const int32_t origin_y = view->map.frame.origin_y;
    const int32_t width    = lv_obj_get_width(view->map.cont);
    const int32_t height   = lv_obj_get_height(view->map.cont);
    lv_obj_set_pos(view->map.canvas, width / 2 - (anchor_px - origin_x),
                   height / 2 - (anchor_py - origin_y));
}

static void frame_request_if_needed(livemap_view_t *view)
{
    if (view->map.loader == NULL || !view->map.have_pixel) {
        return;
    }
    const int32_t width    = lv_obj_get_width(view->map.cont);
    const int32_t height   = lv_obj_get_height(view->map.cont);
    const int32_t origin_x = tile_origin_for_pixel(view->map.anchor_x, width / 2);
    const int32_t origin_y = tile_origin_for_pixel(view->map.anchor_y, height / 2);

    if (view->map.req_valid && view->map.req_level == view->map.level &&
        view->map.req_origin_x == origin_x && view->map.req_origin_y == origin_y) {
        return;
    }

    view->map.req_level    = view->map.level;
    view->map.req_origin_x = origin_x;
    view->map.req_origin_y = origin_y;
    view->map.req_valid    = true;
    view->map.req_pending  = true;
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

static void update_zoom_controls(livemap_view_t *view)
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
    update_zoom_controls(view);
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
    update_zoom_controls(view);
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

    /* Viewport -> tile grid: an axis can span floor((extent-1)/256)+2 tiles. */
    view->map.cols = (display.width > 0 ? (int)(display.width - 1) / MAP_TILE_SIZE + 2 : 0);
    view->map.rows = (display.height > 0 ? (int)(display.height - 1) / MAP_TILE_SIZE + 2 : 0);
    if (view->map.cols <= 0 || view->map.rows <= 0) {
        view->map.cols = 3;
        view->map.rows = 3;
    }
    view->map.canvas_w = view->map.cols * MAP_TILE_SIZE;
    view->map.canvas_h = view->map.rows * MAP_TILE_SIZE;
    view->map.loader   = map_frame_loader_create(view->map.cols, view->map.rows);

    lv_obj_t *map = lv_obj_create(root);
    lv_obj_remove_style_all(map);
    lv_obj_clear_flag(map, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(map, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(map, 0, 0);
    view->map.cont = map;

    /* The canvas holds one pre-decoded frame image; the track line is layered
     * on top in the same container so it pans together with the map. */
    lv_obj_t *canvas = lv_obj_create(map);
    lv_obj_remove_style_all(canvas);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_USER_1);
    lv_obj_set_size(canvas, view->map.canvas_w, view->map.canvas_h);
    lv_obj_set_pos(canvas, 0, 0);
    view->map.canvas = canvas;

    lv_obj_t *frame_img = lv_image_create(canvas);
    lv_obj_remove_style_all(frame_img);
    lv_obj_clear_flag(frame_img, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(frame_img, 0, 0);
    view->map.frame_img = frame_img;

    lv_style_init(&view->style_track);
    lv_style_set_line_color(&view->style_track, COLOR_ORANGE);
    lv_style_set_line_width(&view->style_track, 5);
    lv_style_set_line_opa(&view->style_track, LV_OPA_COVER);
    lv_style_set_line_rounded(&view->style_track, true);

    view->map.line_track = lv_line_create(canvas);
    lv_obj_remove_style_all(view->map.line_track);
    lv_obj_add_style(view->map.line_track, &view->style_track, 0);

    view->map.img_arrow = lv_img_create(map);
    lv_img_set_src(view->map.img_arrow, resource_pool_get_image("gps_arrow_dark"));
    lv_obj_center(view->map.img_arrow);

    view->sport_info.label_info = lv_label_create(root);
    lv_obj_set_style_text_font(
        view->sport_info.label_info,
        resource_pool_get_font(display.is_round ? "bahnschrift_22" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(view->sport_info.label_info, COLOR_INFO, 0);
    lv_label_set_text(view->sport_info.label_info, "LOADING...");
    lv_obj_center(view->sport_info.label_info);
    lv_obj_add_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);

    view->map.spinner = lv_spinner_create(root);
    lv_obj_set_size(view->map.spinner, 64, 64);
    lv_obj_center(view->map.spinner);
    lv_obj_clear_flag(view->map.spinner, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(view->map.spinner, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_width(view->map.spinner, 6, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(view->map.spinner, COLOR_ORANGE, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(view->map.spinner, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(view->map.spinner, LV_OPA_30, LV_PART_MAIN);
    lv_obj_add_flag(view->map.spinner, LV_OBJ_FLAG_HIDDEN);
    lv_spinner_set_anim_params(view->map.spinner, 1000, 200);

    const bool round = display.is_round != 0;

    /*
     * Full-screen map: one bottom bar with Home on the left and the sport HUD
     * on the right.  The bar is a single semi-transparent black capsule with
     * white content, matching the status bar and keeping the map visible.
     */
    lv_obj_t *container = lv_obj_create(root);
    lv_obj_remove_style_all(container);
    lv_obj_clear_flag(container, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(container, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(container, HUD_BG_OPA, 0);
    lv_obj_set_style_radius(container, HUD_RADIUS, 0);
    lv_obj_set_style_border_width(container, 1, 0);
    lv_obj_set_style_border_color(container, lv_color_white(), 0);
    lv_obj_set_style_border_opa(container, HUD_BORDER_OPA, 0);
    lv_obj_set_style_pad_hor(container, HUD_PAD_HOR, 0);
    lv_obj_set_style_pad_ver(container, 0, 0);
    lv_obj_set_flex_flow(container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(container, round ? HUD_COLUMN_GAP_ROUND : HUD_COLUMN_GAP_RECT, 0);
    lv_obj_set_height(container, round ? HUD_HEIGHT_ROUND : HUD_HEIGHT_RECT);
    lv_obj_set_width(container, LV_SIZE_CONTENT);
    /*
     * On a round panel the inscribed safe area stops well above the bottom
     * bezel.  Use half of that bezel as the bottom margin so the bar sits
     * noticeably lower, while its rounded corners and shadow stay inside the
     * visible circle.
     */
    const int32_t bezel         = (int32_t)(display.height - display.safe_height) / 2;
    const int32_t bottom_margin = round ? bezel / 2 : HUD_BOTTOM_MARGIN_RECT;
    lv_obj_align(container, round ? LV_ALIGN_BOTTOM_MID : LV_ALIGN_BOTTOM_LEFT, 0, -bottom_margin);
    view->sport_info.cont = container;

    view->controls.home_btn = home_button_create(container);

    lv_obj_t *divider = lv_obj_create(container);
    lv_obj_remove_style_all(divider);
    lv_obj_clear_flag(divider, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(divider, HUD_DIVIDER_WIDTH,
                    round ? HUD_DIVIDER_HEIGHT_ROUND : HUD_DIVIDER_HEIGHT_RECT);
    lv_obj_set_style_bg_color(divider, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_40, 0);

    lv_obj_t *speed_col = transparent_cont_create(container);
    lv_obj_set_flex_flow(speed_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(speed_col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(speed_col, 1, 0);

    view->sport_info.label_speed = lv_label_create(speed_col);
    lv_obj_set_style_text_font(view->sport_info.label_speed,
                               resource_pool_get_font("bahnschrift_32"), 0);
    lv_obj_set_style_text_color(view->sport_info.label_speed, lv_color_white(), 0);
    lv_label_set_text(view->sport_info.label_speed, "00");

    view->sport_info.label_unit = lv_label_create(speed_col);
    lv_obj_set_style_text_font(view->sport_info.label_unit,
                               resource_pool_get_font("bahnschrift_13"), 0);
    lv_obj_set_style_text_color(view->sport_info.label_unit, lv_color_white(), 0);
    lv_label_set_text(view->sport_info.label_unit, "km/h");

    lv_obj_t *detail_col = transparent_cont_create(container);
    lv_obj_set_flex_flow(detail_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(detail_col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(detail_col, 4, 0);

    view->sport_info.label_trip = image_label_create(detail_col, "trip", round);
    view->sport_info.label_time = image_label_create(detail_col, "alarm", round);

    view->controls.zoom_cont = lv_obj_create(root);
    lv_obj_remove_style_all(view->controls.zoom_cont);
    lv_obj_clear_flag(view->controls.zoom_cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(view->controls.zoom_cont, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(view->controls.zoom_cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(view->controls.zoom_cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(view->controls.zoom_cont, 4, 0);
    lv_obj_align(view->controls.zoom_cont, LV_ALIGN_RIGHT_MID, round ? -26 : -10, 0);

    view->controls.zoom_in_btn =
        map_button_create(view->controls.zoom_cont,
                          resource_pool_get_font(round ? "bahnschrift_32" : "bahnschrift_22"), "+",
                          &view->controls.zoom_in_label);

    lv_obj_t *level_box = lv_obj_create(view->controls.zoom_cont);
    lv_obj_remove_style_all(level_box);
    lv_obj_clear_flag(level_box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(level_box, ZOOM_BUTTON_SIZE, ZOOM_LEVEL_HEIGHT);
    lv_obj_set_style_bg_color(level_box, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(level_box, LV_OPA_80, 0);
    lv_obj_set_style_radius(level_box, 8, 0);
    view->controls.level_box = level_box;
    lv_obj_add_event_cb(level_box, on_level_box_key, LV_EVENT_KEY, view);

    view->controls.zoom_label = lv_label_create(level_box);
    lv_obj_clear_flag(view->controls.zoom_label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(view->controls.zoom_label,
                               resource_pool_get_font(round ? "bahnschrift_22" : "bahnschrift_17"),
                               0);
    lv_obj_set_style_text_color(view->controls.zoom_label, lv_color_black(), 0);
    lv_obj_center(view->controls.zoom_label);

    view->controls.zoom_out_btn =
        map_button_create(view->controls.zoom_cont,
                          resource_pool_get_font(round ? "bahnschrift_32" : "bahnschrift_22"), "-",
                          &view->controls.zoom_out_label);

    lv_obj_add_event_cb(view->controls.zoom_in_btn, on_zoom_in_click, LV_EVENT_CLICKED, view);
    lv_obj_add_event_cb(view->controls.zoom_out_btn, on_zoom_out_click, LV_EVENT_CLICKED, view);

    update_zoom_controls(view);

    view->controls.zoom_timer = lv_timer_create(on_zoom_timer, LIVEMAP_ZOOM_DEBOUNCE_MS, view);
    if (view->controls.zoom_timer != NULL) {
        lv_timer_set_auto_delete(view->controls.zoom_timer, false);
        lv_timer_set_repeat_count(view->controls.zoom_timer, 1);
        lv_timer_pause(view->controls.zoom_timer);
    }

    view->map.poll_timer = lv_timer_create(on_frame_poll, MAP_FRAME_POLL_MS, view);
}

void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course)
{
    lv_image_set_rotation(view->map.img_arrow, (int32_t)(course * 10.0f));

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
    const int32_t half     = (width < height ? width : height) / 2;
    const int32_t deadzone = half * FOLLOW_DEADZONE_PERCENT / 100;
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

void livemap_view_delete(livemap_view_t *view)
{
    if (view->map.poll_timer != NULL) {
        lv_timer_delete(view->map.poll_timer);
        view->map.poll_timer = NULL;
    }
    if (view->controls.zoom_timer != NULL) {
        lv_timer_delete(view->controls.zoom_timer);
        view->controls.zoom_timer = NULL;
    }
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
    free(view->track_simplified);
    free(view->track_points);
    lv_style_reset(&view->style_track);
    memset(view, 0, sizeof(*view));
}
