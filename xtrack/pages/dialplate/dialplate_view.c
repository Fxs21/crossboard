#include "dialplate_view.h"

#include <stdbool.h>
#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_BG_TOP  lv_color_hex(0x333333)
#define COLOR_UNIT    lv_color_hex(0xb3b3b3)
#define COLOR_BTN_BG  lv_color_hex(0x666666)
#define COLOR_BTN_PRS lv_color_hex(0xbbbbbb)
#define COLOR_FOCUS   lv_color_hex(0xff931e)

#define PANEL_RADIUS         27
#define BUTTON_RADIUS        9
#define BUTTON_WIDTH         40
#define BUTTON_HEIGHT        31
#define BUTTON_GAP           80
#define BUTTON_PRESS_W       45
#define BUTTON_PRESS_H       25
#define BUTTON_TRANS_MS      200
#define SUB_INFO_WIDTH       93
#define SUB_INFO_HEIGHT      39
#define BUTTON_ROW_HEIGHT    40
#define SUB_INFO_COUNT       4
#define SUB_INFO_VALUE_LABEL "00"
#define SPEED_LABEL_DEFAULT  "00"
#define BUTTON_PRESS_DELAY   0

/* Round panel geometry, designed for the 466 x 466 AuraS3 display. */
#define ROUND_PANEL_WIDTH     310
#define ROUND_PANEL_HEIGHT    156
#define ROUND_PANEL_TOP       76
#define ROUND_INFO_WIDTH      444
#define ROUND_INFO_HEIGHT     58
#define ROUND_INFO_TOP        244
#define ROUND_BUTTON_TOP      334
#define ROUND_SUB_INFO_WIDTH  104
#define ROUND_SUB_INFO_HEIGHT 52
#define ROUND_TOP_PAD_ROW     2
#define RECT_INFO_HEIGHT      90
#define RECT_INFO_TOP         106
#define RECT_PANEL_HEIGHT     142
#define RECT_SPEED_Y          63
#define RECT_PANEL_Y          (-36)
#define RECT_BUTTON_TOP       (RECT_INFO_TOP + RECT_INFO_HEIGHT)

/* Timeline delays/sizes for the staggered entry. */
#define ANIM_DURATION_MS     500
#define ANIM_PANEL_DELAY_MS  200
#define ANIM_BTN_FIRST_DELAY 500
#define ANIM_BTN_STEP_MS     100
#define ANIM_BTN_COUNT       4

static const lv_font_t *get_font(const char *name)
{
    const lv_font_t *font = resource_pool_get_font(name);
    return font != NULL ? font : LV_FONT_DEFAULT;
}

static void anim_set_height(void *var, int32_t value)
{
    lv_obj_set_height((lv_obj_t *)var, value);
}

static void anim_set_y(void *var, int32_t value)
{
    lv_obj_set_y((lv_obj_t *)var, value);
}

static void anim_set_opa(void *var, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void sub_info_create(lv_obj_t *parent, dialplate_sub_info_t *info, const char *unit_text,
                            bool round)
{
    const int32_t width  = round ? ROUND_SUB_INFO_WIDTH : SUB_INFO_WIDTH;
    const int32_t height = round ? ROUND_SUB_INFO_HEIGHT : SUB_INFO_HEIGHT;

    info->cont = lv_obj_create(parent);
    lv_obj_remove_style_all(info->cont);
    lv_obj_set_size(info->cont, width, height);
    lv_obj_clear_flag(info->cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(info->cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info->cont, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    info->label_value = lv_label_create(info->cont);
    lv_obj_set_style_text_font(info->label_value,
                               get_font(round ? "bahnschrift_22" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(info->label_value, lv_color_white(), 0);
    lv_label_set_text(info->label_value, SUB_INFO_VALUE_LABEL);

    info->label_unit = lv_label_create(info->cont);
    lv_obj_set_style_text_font(info->label_unit,
                               get_font(round ? "bahnschrift_18" : "bahnschrift_13"), 0);
    lv_obj_set_style_text_color(info->label_unit, COLOR_UNIT, 0);
    lv_label_set_text(info->label_unit, unit_text);
}

static lv_obj_t *button_create(lv_obj_t *parent, const char *image_name, int32_t x_offset)
{
    const lv_img_dsc_t *image = resource_pool_get_image(image_name);
    if (image == NULL) {
        return NULL;
    }

    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(button, LV_ALIGN_CENTER, x_offset, 0);
    lv_obj_set_style_bg_img_src(button, image, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, COLOR_BTN_BG, 0);
    lv_obj_set_style_bg_color(button, COLOR_BTN_PRS, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button, COLOR_FOCUS, LV_STATE_FOCUSED);
    lv_obj_set_style_radius(button, BUTTON_RADIUS, 0);
    lv_obj_set_style_width(button, BUTTON_PRESS_W, LV_STATE_PRESSED);
    lv_obj_set_style_height(button, BUTTON_PRESS_H, LV_STATE_PRESSED);

    static lv_style_transition_dsc_t transition;
    static const lv_style_prop_t props[] = {LV_STYLE_WIDTH, LV_STYLE_HEIGHT, LV_STYLE_PROP_INV};
    lv_style_transition_dsc_init(&transition, props, lv_anim_path_ease_out, BUTTON_TRANS_MS,
                                 BUTTON_PRESS_DELAY, NULL);
    lv_obj_set_style_transition(button, &transition, LV_STATE_PRESSED);
    lv_obj_set_style_transition(button, &transition, LV_STATE_FOCUSED);
    lv_obj_update_layout(button);

    return button;
}

static void sub_info_grp_create(lv_obj_t *parent, dialplate_view_t *view, bool round)
{
    static const char *units[SUB_INFO_COUNT] = {"AVG", "Time", "Trip", "Calorie"};
    for (int i = 0; i < SUB_INFO_COUNT; i++) {
        sub_info_create(parent, &view->bottom_info.grp[i], units[i], round);
    }
}

static void top_info_create(lv_obj_t *root, dialplate_view_t *view, int32_t width, int32_t height,
                            int32_t speed_y, bool round)
{
    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_set_size(cont, width, height);
    lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cont, COLOR_BG_TOP, 0);
    lv_obj_set_style_radius(cont, PANEL_RADIUS, 0);
    view->top_info.cont = cont;

    view->top_info.label_speed = lv_label_create(cont);
    lv_obj_set_style_text_font(view->top_info.label_speed,
                               get_font(round ? "bahnschrift_90" : "bahnschrift_65"), 0);
    lv_obj_set_style_text_color(view->top_info.label_speed, lv_color_white(), 0);
    lv_label_set_text(view->top_info.label_speed, SPEED_LABEL_DEFAULT);

    view->top_info.label_unit = lv_label_create(cont);
    lv_obj_set_style_text_font(view->top_info.label_unit,
                               get_font(round ? "bahnschrift_22" : "bahnschrift_17"), 0);
    lv_obj_set_style_text_color(view->top_info.label_unit, lv_color_white(), 0);
    lv_label_set_text(view->top_info.label_unit, "km/h");

    if (round) {
        lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(cont, ROUND_TOP_PAD_ROW, 0);
    } else {
        lv_obj_align(view->top_info.label_speed, LV_ALIGN_TOP_MID, 0, speed_y);
        lv_obj_align_to(view->top_info.label_unit, view->top_info.label_speed,
                        LV_ALIGN_OUT_BOTTOM_MID, 0, 8);
    }
}

static void button_row_create(lv_obj_t *root, dialplate_view_t *view, int32_t width, int32_t top)
{
    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_set_size(cont, width, BUTTON_ROW_HEIGHT);
    lv_obj_align(cont, LV_ALIGN_TOP_MID, 0, top);
    view->btn_cont.cont     = cont;
    view->btn_cont.btn_map        = button_create(cont, "locate", -BUTTON_GAP * 3 / 2);
    view->btn_cont.btn_rec        = button_create(cont, "start", -BUTTON_GAP / 2);
    view->btn_cont.btn_menu       = button_create(cont, "menu", BUTTON_GAP / 2);
    view->btn_cont.btn_brightness = button_create(cont, "brightness", BUTTON_GAP * 3 / 2);
}

static void dialplate_view_create_rect(dialplate_view_t *view, lv_obj_t *root)
{
    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
    lv_obj_set_size(cont, LV_HOR_RES, RECT_INFO_HEIGHT);
    lv_obj_align(cont, LV_ALIGN_TOP_MID, 0, RECT_INFO_TOP);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    view->bottom_info.cont = cont;
    sub_info_grp_create(cont, view, false);

    top_info_create(root, view, LV_HOR_RES, RECT_PANEL_HEIGHT, RECT_SPEED_Y, false);
    lv_obj_set_y(view->top_info.cont, RECT_PANEL_Y);

    button_row_create(root, view, LV_HOR_RES, RECT_BUTTON_TOP);
}

static void dialplate_view_create_round(dialplate_view_t *view, lv_obj_t *root)
{
    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_set_size(cont, ROUND_INFO_WIDTH, ROUND_INFO_HEIGHT);
    lv_obj_align(cont, LV_ALIGN_TOP_MID, 0, ROUND_INFO_TOP);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    view->bottom_info.cont = cont;
    sub_info_grp_create(cont, view, true);

    top_info_create(root, view, ROUND_PANEL_WIDTH, ROUND_PANEL_HEIGHT, 0, true);
    lv_obj_align(view->top_info.cont, LV_ALIGN_TOP_MID, 0, ROUND_PANEL_TOP);

    button_row_create(root, view, ROUND_INFO_WIDTH, ROUND_BUTTON_TOP);
}

static void appear_timeline_add(lv_anim_timeline_t *timeline, lv_obj_t *obj,
                                lv_anim_exec_xcb_t exec_cb, int32_t start, int32_t end,
                                uint32_t start_time)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_exec_cb(&anim, exec_cb);
    lv_anim_set_values(&anim, start, end);
    lv_anim_set_time(&anim, ANIM_DURATION_MS);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_set_early_apply(&anim, true);
    lv_anim_timeline_add(timeline, start_time, &anim);
}

static void appear_timeline_build(dialplate_view_t *view)
{
    view->anim_timeline = lv_anim_timeline_create();
    if (view->anim_timeline == NULL) {
        return;
    }

    /* Geometry is sampled before the timeline starts, because the first
     * animations move the panels to their off-screen start positions. */
    const int32_t top_y         = lv_obj_get_y(view->top_info.cont);
    const int32_t info_y        = lv_obj_get_y(view->bottom_info.cont);
    const int32_t button_height = lv_obj_get_height(view->btn_cont.btn_rec);

    appear_timeline_add(view->anim_timeline, view->top_info.cont, anim_set_y,
                        -lv_obj_get_height(view->top_info.cont), top_y, 0);
    appear_timeline_add(view->anim_timeline, view->bottom_info.cont, anim_set_y,
                        -lv_obj_get_height(view->bottom_info.cont), info_y, ANIM_PANEL_DELAY_MS);
    appear_timeline_add(view->anim_timeline, view->bottom_info.cont, anim_set_opa, LV_OPA_TRANSP,
                        LV_OPA_COVER, ANIM_PANEL_DELAY_MS);

    lv_obj_t *buttons[ANIM_BTN_COUNT] = {view->btn_cont.btn_map, view->btn_cont.btn_rec,
                                         view->btn_cont.btn_menu,
                                         view->btn_cont.btn_brightness};
    for (int i = 0; i < ANIM_BTN_COUNT; i++) {
        appear_timeline_add(view->anim_timeline, buttons[i], anim_set_height, 0, button_height,
                            ANIM_BTN_FIRST_DELAY + (uint32_t)i * ANIM_BTN_STEP_MS);
    }
}

void dialplate_view_create(dialplate_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));

    hal_display_info_t display;
    hal_display_get_info(&display);
    if (display.is_round) {
        dialplate_view_create_round(view, root);
    } else {
        dialplate_view_create_rect(view, root);
    }

    appear_timeline_build(view);
}

void dialplate_view_appear_animation_start(dialplate_view_t *view)
{
    if (view->anim_timeline != NULL) {
        lv_anim_timeline_set_reverse(view->anim_timeline, false);
        lv_anim_timeline_start(view->anim_timeline);
    }
}

void dialplate_view_delete(dialplate_view_t *view)
{
    if (view->anim_timeline != NULL) {
        lv_anim_timeline_delete(view->anim_timeline);
        view->anim_timeline = NULL;
    }
    memset(view, 0, sizeof(*view));
}
