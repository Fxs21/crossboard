#include "livemap_view.h"

#include <stdbool.h>
#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_ORANGE            lv_color_hex(0xff931e)
#define COLOR_INFO              lv_color_hex(0x999999)
#define SPORT_INFO_WIDTH        159
#define SPORT_INFO_ROUND_WIDTH  236
#define SPORT_INFO_HEIGHT       66
#define SPORT_INFO_ROUND_HEIGHT 86
#define SPORT_INFO_EDGE_MARGIN  12
#define MAP_SCALE               5000.0f
#define TRACK_POINT_LIMIT       512

static lv_obj_t *image_label_create(lv_obj_t *parent, const char *image_name, int32_t y_offset,
                                    bool round)
{
    const lv_img_dsc_t *image = resource_pool_get_image(image_name);
    if (image == NULL) {
        return NULL;
    }

    lv_obj_t *image_obj = lv_img_create(parent);
    lv_img_set_src(image_obj, image);
    lv_obj_align(image_obj, LV_ALIGN_TOP_MID, round ? 26 : 0, y_offset);

    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(
        label, resource_pool_get_font(round ? "bahnschrift_18" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_label_set_text(label, "--");
    lv_obj_align_to(label, image_obj, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    return label;
}

void livemap_view_create(livemap_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));

    lv_obj_set_style_bg_color(root, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    hal_display_info_t display;
    hal_display_get_info(&display);
    const int32_t map_width  = display.is_round ? display.safe_width : LV_HOR_RES;
    const int32_t map_height = display.is_round ? display.safe_height : LV_VER_RES;

    lv_obj_t *map = lv_obj_create(root);
    lv_obj_remove_style_all(map);
    lv_obj_clear_flag(map, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(map, map_width, map_height);
    lv_obj_center(map);
    view->map.cont = map;

    lv_style_init(&view->style_track);
    lv_style_set_line_color(&view->style_track, COLOR_ORANGE);
    lv_style_set_line_width(&view->style_track, 5);
    lv_style_set_line_opa(&view->style_track, LV_OPA_COVER);
    lv_style_set_line_rounded(&view->style_track, true);

    view->map.line_track = lv_line_create(map);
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

    lv_obj_t *container = lv_obj_create(root);
    lv_obj_remove_style_all(container);
    lv_obj_clear_flag(container, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(container, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(container, LV_OPA_60, 0);
    lv_obj_set_style_radius(container, 10, 0);
    lv_obj_set_style_shadow_width(container, 10, 0);
    lv_obj_set_style_shadow_color(container, lv_color_black(), 0);

    if (display.is_round) {
        const int32_t bottom_margin =
            (display.height - display.safe_height) / 2 + SPORT_INFO_EDGE_MARGIN;
        lv_obj_set_size(container, SPORT_INFO_ROUND_WIDTH, SPORT_INFO_ROUND_HEIGHT);
        lv_obj_align(container, LV_ALIGN_BOTTOM_MID, 0, -bottom_margin);
    } else {
        lv_obj_set_size(container, SPORT_INFO_WIDTH, SPORT_INFO_HEIGHT);
        lv_obj_align(container, LV_ALIGN_BOTTOM_LEFT, -10, 10);
    }
    view->sport_info.cont = container;

    const bool round = display.is_round != 0;

    view->sport_info.label_speed = lv_label_create(container);
    lv_obj_set_style_text_font(view->sport_info.label_speed,
                               resource_pool_get_font(round ? "bahnschrift_44" : "bahnschrift_32"),
                               0);
    lv_obj_set_style_text_color(view->sport_info.label_speed, lv_color_white(), 0);
    lv_label_set_text(view->sport_info.label_speed, "00");
    lv_obj_align(view->sport_info.label_speed, LV_ALIGN_LEFT_MID, round ? 24 : 20,
                 round ? -18 : -10);

    view->sport_info.label_unit = lv_label_create(container);
    lv_obj_set_style_text_font(view->sport_info.label_unit,
                               resource_pool_get_font(round ? "bahnschrift_18" : "bahnschrift_13"),
                               0);
    lv_obj_set_style_text_color(view->sport_info.label_unit, lv_color_white(), 0);
    lv_label_set_text(view->sport_info.label_unit, "km/h");
    lv_obj_align_to(view->sport_info.label_unit, view->sport_info.label_speed,
                    LV_ALIGN_OUT_BOTTOM_MID, 0, 3);

    view->sport_info.label_trip = image_label_create(container, "trip", round ? 14 : 10, round);
    view->sport_info.label_time = image_label_create(container, "alarm", round ? 40 : 30, round);
}

void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course)
{
    lv_image_set_rotation(view->map.img_arrow, (int32_t)(course * 10.0f));

    if (!view->track_ref_valid) {
        view->track_ref_latitude  = latitude;
        view->track_ref_longitude = longitude;
        view->track_ref_valid     = true;
        return;
    }

    if (view->track_count >= TRACK_POINT_LIMIT || view->map.line_track == NULL) {
        return;
    }

    const lv_coord_t width  = lv_obj_get_width(view->map.cont);
    const lv_coord_t height = lv_obj_get_height(view->map.cont);
    lv_coord_t x = width / 2 + (lv_coord_t)((longitude - view->track_ref_longitude) * MAP_SCALE);
    lv_coord_t y = height / 2 - (lv_coord_t)((latitude - view->track_ref_latitude) * MAP_SCALE);
    const lv_coord_t x_max = width > 0 ? width - 1 : 0;
    const lv_coord_t y_max = height > 0 ? height - 1 : 0;
    if (x < 0) {
        x = 0;
    } else if (x > x_max) {
        x = x_max;
    }
    if (y < 0) {
        y = 0;
    } else if (y > y_max) {
        y = y_max;
    }

    view->track_points[view->track_count].x = x;
    view->track_points[view->track_count].y = y;
    view->track_count++;
    lv_line_set_points(view->map.line_track, view->track_points, (uint32_t)view->track_count);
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
    lv_obj_delete(view->sport_info.cont);
    lv_obj_delete(view->sport_info.label_info);
    lv_obj_delete(view->map.cont);
    lv_style_reset(&view->style_track);
    memset(view, 0, sizeof(*view));
}
