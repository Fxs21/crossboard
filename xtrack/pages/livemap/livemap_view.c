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
#define MAP_TILE_GRID               LIVEMAP_TILE_GRID
#define MAP_CANVAS_SIZE             (MAP_TILE_SIZE * MAP_TILE_GRID)
#define MAP_PATH_CHARS              256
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
#define TRACK_SIMPLIFY_TOLERANCE_PX 1.5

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

static int32_t tile_origin_for_pixel(int32_t pixel, int32_t viewport_half)
{
    const int32_t value = pixel - viewport_half;
    int32_t remainder   = value % MAP_TILE_SIZE;
    if (remainder < 0) {
        remainder += MAP_TILE_SIZE;
    }
    return value - remainder;
}

static void render_track(livemap_view_t *view)
{
    if (view->map.line_track == NULL) {
        return;
    }

    const track_store_t *store = dp_track_get_store();

    if (view->track_cache_valid && view->track_version == store->version &&
        view->track_level == view->map.level && view->track_origin_x == view->map.tile_origin_x &&
        view->track_origin_y == view->map.tile_origin_y) {
        return;
    }

    view->track_version     = store->version;
    view->track_level       = view->map.level;
    view->track_origin_x    = view->map.tile_origin_x;
    view->track_origin_y    = view->map.tile_origin_y;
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
    const int shift = TRACK_STORE_LEVEL - view->map.level;
    for (size_t i = 0; i < raw_count; i++) {
        track_store_point_t point;
        if (!track_store_at(store, i, &point)) {
            continue;
        }
        const int32_t map_x = shift > 0 ? point.x >> shift : point.x;
        const int32_t map_y = shift > 0 ? point.y >> shift : point.y;
        track_simplifier_push(&simplifier, (double)(map_x - view->map.tile_origin_x),
                              (double)(map_y - view->map.tile_origin_y));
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

static void tile_grid_update(livemap_view_t *view, int32_t origin_x, int32_t origin_y)
{
    view->map.tile_origin_x   = origin_x;
    view->map.tile_origin_y   = origin_y;
    view->map.tile_grid_valid = true;

    char path[MAP_PATH_CHARS];
    for (int row = 0; row < MAP_TILE_GRID; row++) {
        for (int col = 0; col < MAP_TILE_GRID; col++) {
            lv_obj_t *tile       = view->map.tiles[row * MAP_TILE_GRID + col];
            const int32_t tile_x = origin_x / MAP_TILE_SIZE + col;
            const int32_t tile_y = origin_y / MAP_TILE_SIZE + row;
            const bool found     = tile_x >= 0 && tile_y >= 0 &&
                               hal_map_get_tile_path(view->map.level, (uint32_t)tile_x,
                                                     (uint32_t)tile_y, path, sizeof(path));
            lv_image_set_src(tile, found ? path : NULL);
        }
    }
}

static void map_position_update(livemap_view_t *view, int32_t pixel_x, int32_t pixel_y)
{
    const int32_t width    = lv_obj_get_width(view->map.cont);
    const int32_t height   = lv_obj_get_height(view->map.cont);
    const int32_t origin_x = tile_origin_for_pixel(pixel_x, width / 2);
    const int32_t origin_y = tile_origin_for_pixel(pixel_y, height / 2);

    if (!view->map.tile_grid_valid || origin_x != view->map.tile_origin_x ||
        origin_y != view->map.tile_origin_y) {
        tile_grid_update(view, origin_x, origin_y);
        render_track(view);
    }

    lv_obj_set_pos(view->map.canvas, width / 2 - (pixel_x - origin_x),
                   height / 2 - (pixel_y - origin_y));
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

    view->map.level           = level;
    view->map.tile_grid_valid = false;

    if (view->map.has_position) {
        int32_t pixel_x = 0;
        int32_t pixel_y = 0;
        map_coord_to_pixel(view->map.last_latitude, view->map.last_longitude, level,
                           view->map.wgs84, &pixel_x, &pixel_y);
        map_position_update(view, pixel_x, pixel_y);
    } else {
        render_track(view);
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

    lv_obj_t *map = lv_obj_create(root);
    lv_obj_remove_style_all(map);
    lv_obj_clear_flag(map, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(map, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(map, 0, 0);
    view->map.cont = map;

    lv_obj_t *canvas = lv_obj_create(map);
    lv_obj_remove_style_all(canvas);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_USER_1);
    lv_obj_set_size(canvas, MAP_CANVAS_SIZE, MAP_CANVAS_SIZE);
    lv_obj_set_pos(canvas, 0, 0);
    view->map.canvas = canvas;

    for (int row = 0; row < MAP_TILE_GRID; row++) {
        for (int col = 0; col < MAP_TILE_GRID; col++) {
            lv_obj_t *tile = lv_img_create(canvas);
            lv_obj_remove_style_all(tile);
            lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_size(tile, MAP_TILE_SIZE, MAP_TILE_SIZE);
            lv_obj_set_pos(tile, col * MAP_TILE_SIZE, row * MAP_TILE_SIZE);
            view->map.tiles[row * MAP_TILE_GRID + col] = tile;
        }
    }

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
}

void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course)
{
    lv_image_set_rotation(view->map.img_arrow, (int32_t)(course * 10.0f));

    view->map.last_latitude  = latitude;
    view->map.last_longitude = longitude;
    view->map.has_position   = true;

    int32_t pixel_x = 0;
    int32_t pixel_y = 0;
    map_coord_to_pixel(latitude, longitude, view->map.level, view->map.wgs84, &pixel_x, &pixel_y);
    map_position_update(view, pixel_x, pixel_y);
    render_track(view);
}

void livemap_view_set_loading_visible(livemap_view_t *view, bool visible)
{
    if (visible) {
        lv_obj_clear_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);
    }
}

void livemap_view_delete(livemap_view_t *view)
{
    if (view->controls.zoom_timer != NULL) {
        lv_timer_delete(view->controls.zoom_timer);
        view->controls.zoom_timer = NULL;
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
