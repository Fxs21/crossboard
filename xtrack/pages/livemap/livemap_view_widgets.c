#include "livemap_view_internal.h"

#include <stdbool.h>
#include <stddef.h>

#include "resource_pool.h"

#define IMAGE_LABEL_COLUMN_GAP   5
#define HUD_BG_OPA               LV_OPA_30
#define HUD_RADIUS               16
#define HUD_BORDER_WIDTH         1
#define HUD_BORDER_OPA           LV_OPA_20
#define HUD_PAD_HOR              8
#define HUD_HEIGHT_ROUND         60
#define HUD_HEIGHT_RECT          48
#define HUD_BOTTOM_MARGIN_RECT   8
#define HUD_COLUMN_GAP_ROUND     6
#define HUD_COLUMN_GAP_RECT      4
#define HUD_DIVIDER_WIDTH        1
#define HUD_DIVIDER_HEIGHT_ROUND 24
#define HUD_DIVIDER_HEIGHT_RECT  20
#define HUD_DIVIDER_OPA          LV_OPA_40
#define HUD_SPEED_PAD_ROW        1
#define HUD_DETAIL_PAD_ROW       4
#define ZOOM_BUTTON_SIZE         56
#define ZOOM_LEVEL_HEIGHT        28
#define ZOOM_BUTTON_RADIUS       16
#define ZOOM_LEVEL_RADIUS        8
#define ZOOM_BUTTON_GAP          4
#define ZOOM_RIGHT_MARGIN_ROUND  26
#define ZOOM_RIGHT_MARGIN_RECT   10
#define ZOOM_LABEL_RADIUS        8
#define HOME_BUTTON_SIZE         48
#define HOME_BUTTON_RADIUS       8
#define SPINNER_SIZE             64
#define SPINNER_ARC_WIDTH        6
#define SPINNER_PERIOD_MS        1000
#define SPINNER_ARC_DEG          200
#define SPINNER_TRACK_OPA        LV_OPA_30
#define TRACK_LINE_WIDTH         5
#define ARROW_IMAGE_NAME         "gps_arrow_dark"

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
    lv_obj_set_style_pad_column(row, IMAGE_LABEL_COLUMN_GAP, 0);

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
    lv_obj_set_style_radius(button, HOME_BUTTON_RADIUS, 0);

    lv_obj_t *label = lv_label_create(button);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_label_set_text(label, LV_SYMBOL_HOME);
    lv_obj_center(label);
    return button;
}

void livemap_view_widgets_create_map(livemap_view_t *view, lv_obj_t *root)
{
    lv_obj_t *map = lv_obj_create(root);
    lv_obj_remove_style_all(map);
    lv_obj_clear_flag(map, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(map, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(map, 0, 0);
    view->map.cont = map;

    /*
     * The canvas holds one pre-decoded frame image; the track line is layered
     * on top in the same container so it pans together with the map.  The
     * full-screen layer carries USER_1 so simulator round-screen clipping
     * checks skip the deliberate map background.
     */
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
    lv_style_set_line_color(&view->style_track, LIVEMAP_COLOR_ORANGE);
    lv_style_set_line_width(&view->style_track, TRACK_LINE_WIDTH);
    lv_style_set_line_opa(&view->style_track, LV_OPA_COVER);
    lv_style_set_line_rounded(&view->style_track, true);

    view->map.line_track = lv_line_create(canvas);
    lv_obj_remove_style_all(view->map.line_track);
    lv_obj_add_style(view->map.line_track, &view->style_track, 0);

    view->map.img_arrow = lv_img_create(map);
    lv_img_set_src(view->map.img_arrow, resource_pool_get_image(ARROW_IMAGE_NAME));
    lv_obj_center(view->map.img_arrow);
}

void livemap_view_widgets_create_loading(livemap_view_t *view, lv_obj_t *root,
                                         const hal_display_info_t *display)
{
    view->sport_info.label_info = lv_label_create(root);
    lv_obj_set_style_text_font(
        view->sport_info.label_info,
        resource_pool_get_font(display->is_round ? "bahnschrift_22" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(view->sport_info.label_info, LIVEMAP_COLOR_INFO, 0);
    lv_label_set_text(view->sport_info.label_info, "LOADING...");
    lv_obj_center(view->sport_info.label_info);
    lv_obj_add_flag(view->sport_info.label_info, LV_OBJ_FLAG_HIDDEN);

    view->map.spinner = lv_spinner_create(root);
    lv_obj_set_size(view->map.spinner, SPINNER_SIZE, SPINNER_SIZE);
    lv_obj_center(view->map.spinner);
    lv_obj_clear_flag(view->map.spinner, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(view->map.spinner, SPINNER_ARC_WIDTH, LV_PART_MAIN);
    lv_obj_set_style_arc_width(view->map.spinner, SPINNER_ARC_WIDTH, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(view->map.spinner, LIVEMAP_COLOR_ORANGE, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(view->map.spinner, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(view->map.spinner, SPINNER_TRACK_OPA, LV_PART_MAIN);
    lv_obj_add_flag(view->map.spinner, LV_OBJ_FLAG_HIDDEN);
    lv_spinner_set_anim_params(view->map.spinner, SPINNER_PERIOD_MS, SPINNER_ARC_DEG);
}

void livemap_view_widgets_create_hud(livemap_view_t *view, lv_obj_t *root,
                                     const hal_display_info_t *display)
{
    const bool round = display->is_round != 0;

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
    lv_obj_set_style_border_width(container, HUD_BORDER_WIDTH, 0);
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
    const int32_t bezel         = (int32_t)(display->height - display->safe_height) / 2;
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
    lv_obj_set_style_bg_opa(divider, HUD_DIVIDER_OPA, 0);

    lv_obj_t *speed_col = transparent_cont_create(container);
    lv_obj_set_flex_flow(speed_col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(speed_col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(speed_col, HUD_SPEED_PAD_ROW, 0);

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
    lv_obj_set_style_pad_row(detail_col, HUD_DETAIL_PAD_ROW, 0);

    view->sport_info.label_trip = image_label_create(detail_col, "trip", round);
    view->sport_info.label_time = image_label_create(detail_col, "alarm", round);
}

void livemap_view_widgets_create_zoom(livemap_view_t *view, lv_obj_t *root,
                                      const hal_display_info_t *display)
{
    const bool round = display->is_round != 0;

    view->controls.zoom_cont = lv_obj_create(root);
    lv_obj_remove_style_all(view->controls.zoom_cont);
    lv_obj_clear_flag(view->controls.zoom_cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(view->controls.zoom_cont, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(view->controls.zoom_cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(view->controls.zoom_cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(view->controls.zoom_cont, ZOOM_BUTTON_GAP, 0);
    lv_obj_align(view->controls.zoom_cont, LV_ALIGN_RIGHT_MID,
                 round ? -ZOOM_RIGHT_MARGIN_ROUND : -ZOOM_RIGHT_MARGIN_RECT, 0);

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
    lv_obj_set_style_radius(level_box, ZOOM_LEVEL_RADIUS, 0);
    view->controls.level_box = level_box;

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
}
