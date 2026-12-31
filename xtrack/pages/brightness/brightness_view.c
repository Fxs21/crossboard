#include "brightness_view.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_BG     lv_color_hex(0x000000)
#define COLOR_TITLE  lv_color_hex(0xb3b3b3)
#define COLOR_ACCENT lv_color_hex(0xff931e)
#define COLOR_TRACK  lv_color_hex(0x333333)

#define PERCENT_MIN 0
#define PERCENT_MAX 100

#define PERCENT_TEXT_CHARS 32
#define PERCENT_TOP_OFFSET 38

#define SLIDER_HEIGHT      24
#define TITLE_FONT_ROUND   "bahnschrift_18"
#define ICON_TOP_ROUND     86
#define TITLE_TOP_ROUND    150
#define SLIDER_TOP_ROUND   274
#define SLIDER_WIDTH_ROUND 340
#define SLIDER_PAD_ROUND   28

#define TITLE_FONT_RECT   "bahnschrift_13"
#define ICON_TOP_RECT     4
#define TITLE_TOP_RECT    48
#define SLIDER_TOP_RECT   150
#define SLIDER_WIDTH_RECT 280
#define SLIDER_PAD_RECT   24

static const lv_font_t *get_font(const char *name)
{
    const lv_font_t *font = resource_pool_get_font(name);
    return font != NULL ? font : LV_FONT_DEFAULT;
}

static void style_label(lv_obj_t *label, const char *font_name, lv_color_t color)
{
    lv_obj_set_style_text_font(label, get_font(font_name), 0);
    lv_obj_set_style_text_color(label, color, 0);
}

static lv_obj_t *slider_create(lv_obj_t *root, int32_t width, int32_t hit_pad)
{
    lv_obj_t *slider = lv_slider_create(root);
    lv_obj_set_size(slider, width, SLIDER_HEIGHT);
    lv_obj_remove_flag(slider, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_slider_set_range(slider, PERCENT_MIN, PERCENT_MAX);
    lv_obj_set_style_bg_color(slider, COLOR_TRACK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, SLIDER_HEIGHT / 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, COLOR_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, SLIDER_HEIGHT / 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    /* Leave the whole track easy to hit with a finger, not just the knob. */
    lv_obj_set_ext_click_area(slider, hit_pad);
    return slider;
}

void brightness_view_create(brightness_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));
    view->root = root;

    lv_obj_set_style_bg_color(root, COLOR_BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    hal_display_info_t display;
    hal_display_get_info(&display);
    const bool round = display.is_round != 0;

    const char *title_font   = round ? TITLE_FONT_ROUND : TITLE_FONT_RECT;
    const int32_t icon_top   = round ? ICON_TOP_ROUND : ICON_TOP_RECT;
    const int32_t title_top  = round ? TITLE_TOP_ROUND : TITLE_TOP_RECT;
    const int32_t slider_top = round ? SLIDER_TOP_ROUND : SLIDER_TOP_RECT;
    const int32_t slider_w   = round ? SLIDER_WIDTH_ROUND : SLIDER_WIDTH_RECT;
    const int32_t hit_pad    = round ? SLIDER_PAD_ROUND : SLIDER_PAD_RECT;

    const lv_img_dsc_t *icon_img = resource_pool_get_image("brightness");
    if (icon_img != NULL) {
        view->icon = lv_image_create(root);
        lv_image_set_src(view->icon, icon_img);
        lv_obj_set_style_image_recolor(view->icon, COLOR_ACCENT, 0);
        lv_obj_set_style_image_recolor_opa(view->icon, LV_OPA_COVER, 0);
        lv_obj_align(view->icon, LV_ALIGN_TOP_MID, 0, icon_top);
    }

    view->label_title = lv_label_create(root);
    style_label(view->label_title, title_font, COLOR_TITLE);
    lv_label_set_text(view->label_title, "Brightness");
    lv_obj_align(view->label_title, LV_ALIGN_TOP_MID, 0, title_top);

    view->label_percent = lv_label_create(root);
    /* bahnschrift private fonts do not include '%'; the Montserrat default set
     * covers ASCII and is enabled on both PC and board (32 on PC, 48 on board). */
    lv_obj_set_style_text_font(view->label_percent, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(view->label_percent, lv_color_white(), 0);
    lv_label_set_text(view->label_percent, "100%");
    lv_obj_align(view->label_percent, LV_ALIGN_TOP_MID, 0, title_top + PERCENT_TOP_OFFSET);

    view->slider = slider_create(root, slider_w, hit_pad);
    lv_obj_align(view->slider, LV_ALIGN_TOP_MID, 0, slider_top);
}

void brightness_view_delete(brightness_view_t *view)
{
    memset(view, 0, sizeof(*view));
}

void brightness_view_set_percent(brightness_view_t *view, uint8_t percent)
{
    char text[PERCENT_TEXT_CHARS];

    if (percent > PERCENT_MAX) {
        percent = PERCENT_MAX;
    }
    if (view->slider != NULL) {
        lv_slider_set_value(view->slider, percent, LV_ANIM_OFF);
    }
    if (view->label_percent != NULL) {
        snprintf(text, sizeof(text), "%u%%", (unsigned)percent);
        lv_label_set_text(view->label_percent, text);
    }
}
