/**
 * @file  dialplate_view.c
 * @brief Home screen view -- left debug info, right arc of page entries
 *
 * The round AuraS3 screen uses the high-contrast dark layout: information on
 * the left side and a curved column of icon-only entries on the right.
 * Rectangular displays keep the same left/right split in a compact form.
 */
#include "dialplate_view.h"

#include <stdbool.h>
#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_BG       lv_color_hex(0x000000)
#define COLOR_MUTED    lv_color_hex(0xb3b3b3)
#define COLOR_ACCENT   lv_color_hex(0xff931e)
#define COLOR_ICON     lv_color_hex(0xb3b3b3)
#define COLOR_PRESS_BG lv_color_hex(0x222222)

#define ENTRY_BUTTON_SIZE_R 60
#define ENTRY_BUTTON_SIZE_S 48
#define ENTRY_ICON_SIZE     36
#define ENTRY_PRESS_DELTA   2

#define DEBUG_TOP_ROUND   122
#define DEBUG_LEFT_ROUND  54
#define DEBUG_WIDTH_ROUND 216
#define TIME_FONT_ROUND   "montserrat_48"
#define DATE_FONT_ROUND   "bahnschrift_22"
#define DEBUG_FONT_ROUND  "bahnschrift_18"
#define DEBUG_TAG_ROUND   "bahnschrift_18"

#define DEBUG_TOP_RECT   52
#define DEBUG_LEFT_RECT  20
#define DEBUG_WIDTH_RECT 220
#define TIME_FONT_RECT   "montserrat_32"
#define DATE_FONT_RECT   "bahnschrift_17"
#define DEBUG_FONT_RECT  "bahnschrift_13"
#define DEBUG_TAG_RECT   "bahnschrift_13"

#define ANIM_DURATION_MS 400
#define ANIM_DEBUG_DELAY 100
#define ANIM_ENTRY_DELAY 180
#define ANIM_ENTRY_STEP  80

static const lv_font_t *get_font(const char *name)
{
    if (strcmp(name, "montserrat_48") == 0) {
        return &lv_font_montserrat_48;
    }
    if (strcmp(name, "montserrat_32") == 0) {
        return &lv_font_montserrat_32;
    }
    const lv_font_t *font = resource_pool_get_font(name);
    return font != NULL ? font : LV_FONT_DEFAULT;
}

static void anim_set_y(void *var, int32_t value)
{
    lv_obj_set_y((lv_obj_t *)var, value);
}

static void anim_set_x(void *var, int32_t value)
{
    lv_obj_set_x((lv_obj_t *)var, value);
}

static void anim_set_opa(void *var, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static lv_obj_t *icon_button_create(lv_obj_t *parent, const char *image_name, int32_t button_size,
                                    int32_t icon_size)
{
    const lv_img_dsc_t *image = resource_pool_get_image(image_name);
    if (image == NULL) {
        return NULL;
    }

    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(button, button_size, button_size);
    lv_obj_set_style_bg_color(button, COLOR_PRESS_BG, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_60, LV_STATE_PRESSED);
    lv_obj_set_style_translate_x(button, ENTRY_PRESS_DELTA, LV_STATE_PRESSED);
    lv_obj_set_style_radius(button, button_size / 2, 0);

    lv_obj_t *icon = lv_img_create(button);
    lv_img_set_src(icon, image);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor(icon, COLOR_ICON, 0);
    lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(icon, lv_color_white(), LV_STATE_PRESSED);
    lv_obj_set_style_image_recolor(icon, COLOR_ACCENT, LV_STATE_FOCUSED);
    lv_obj_center(icon);
    const uint32_t largest = image->header.w > image->header.h ? image->header.w : image->header.h;
    if (largest > (uint32_t)icon_size) {
        const uint32_t zoom = (uint32_t)(((uint32_t)icon_size * LV_SCALE_NONE) / largest);
        lv_image_set_scale(icon, zoom);
    } else if (largest < 24u) {
        /* Small imported symbols are kept crisp enough to read in a 60 px target. */
        const uint32_t zoom = (uint32_t)((30u * LV_SCALE_NONE) / largest);
        lv_image_set_scale(icon, zoom);
    }
    return button;
}

static void debug_label_create(lv_obj_t *parent, lv_obj_t **out_label, const char *font_name,
                               lv_color_t color, const char *text)
{
    *out_label = lv_label_create(parent);
    lv_obj_set_width(*out_label, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(*out_label, get_font(font_name), 0);
    lv_obj_set_style_text_color(*out_label, color, 0);
    lv_label_set_text(*out_label, text);
}

static void debug_panel_create(dialplate_view_t *view, lv_obj_t *root, bool round)
{
    const int32_t left  = round ? DEBUG_LEFT_ROUND : DEBUG_LEFT_RECT;
    const int32_t top   = round ? DEBUG_TOP_ROUND : DEBUG_TOP_RECT;
    const int32_t width = round ? DEBUG_WIDTH_ROUND : DEBUG_WIDTH_RECT;

    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(cont, left, top);
    lv_obj_set_size(cont, width, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(cont, round ? 6 : 4, 0);
    view->debug.cont = cont;

    debug_label_create(cont, &view->debug.label_tag, round ? DEBUG_TAG_ROUND : DEBUG_TAG_RECT,
                       COLOR_ACCENT, "DEBUG");
    debug_label_create(cont, &view->debug.label_time, round ? TIME_FONT_ROUND : TIME_FONT_RECT,
                       lv_color_white(), "--:--");
    debug_label_create(cont, &view->debug.label_datetime, round ? DATE_FONT_ROUND : DATE_FONT_RECT,
                       COLOR_MUTED, "--- --");
    debug_label_create(cont, &view->debug.label_debug, round ? DEBUG_FONT_ROUND : DEBUG_FONT_RECT,
                       COLOR_MUTED, "UP --:--:--");
    lv_obj_set_style_text_line_space(view->debug.label_debug, round ? 3 : 1, 0);
    lv_obj_set_width(view->debug.label_debug, width);
    lv_label_set_text(view->debug.label_debug, "UP --:--:--\nGPS N/A\nBAT N/A");
}

static void entry_place_center(lv_obj_t *button, int32_t cx, int32_t cy, int32_t button_size)
{
    if (button != NULL) {
        lv_obj_set_pos(button, cx - button_size / 2, cy - button_size / 2);
    }
}

static void entries_create(dialplate_view_t *view, lv_obj_t *root, bool round)
{
    hal_display_info_t display;
    hal_display_get_info(&display);
    const int32_t center_x    = display.width / 2;
    const int32_t center_y    = display.height / 2;
    const int32_t button_size = round ? ENTRY_BUTTON_SIZE_R : ENTRY_BUTTON_SIZE_S;

    lv_obj_t *cont = lv_obj_create(root);
    lv_obj_remove_style_all(cont);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(cont, display.width, display.height);
    lv_obj_set_pos(cont, 0, 0);
    view->entries.cont = cont;

    /* Arc offsets from the screen centre, top to bottom. */
    static const int32_t offsets_round[][2] = {
        {84, -137}, /* Welcome */
        {154, -58}, /* Clock */
        {157, 46},  /* Map */
        {105, 127}, /* System info */
    };
    static const int32_t offsets_rect[][2] = {
        {70, -92},
        {128, -36},
        {132, 38},
        {78, 96},
    };
    const int32_t (*offsets)[2] = round ? offsets_round : offsets_rect;

    view->entries.btn_welcome = icon_button_create(cont, "start", button_size, ENTRY_ICON_SIZE);
    view->entries.btn_clock   = icon_button_create(cont, "clock", button_size, ENTRY_ICON_SIZE);
    view->entries.btn_map = icon_button_create(cont, "map_location", button_size, ENTRY_ICON_SIZE);
    view->entries.btn_system_info =
        icon_button_create(cont, "system_info", button_size, ENTRY_ICON_SIZE);
    entry_place_center(view->entries.btn_welcome, center_x + offsets[0][0],
                       center_y + offsets[0][1], button_size);
    entry_place_center(view->entries.btn_clock, center_x + offsets[1][0], center_y + offsets[1][1],
                       button_size);
    entry_place_center(view->entries.btn_map, center_x + offsets[2][0], center_y + offsets[2][1],
                       button_size);
    entry_place_center(view->entries.btn_system_info, center_x + offsets[3][0],
                       center_y + offsets[3][1], button_size);

    /* Settings sits at the bottom centre with the same button/icon size as the
     * four arc entries. Brightness lives inside Settings. */
    view->entries.btn_settings = icon_button_create(cont, "settings", button_size, ENTRY_ICON_SIZE);
    if (round) {
        entry_place_center(view->entries.btn_settings, center_x, center_y + 154, button_size);
    } else {
        entry_place_center(view->entries.btn_settings, 44, display.height - 45, button_size);
    }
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

    lv_obj_update_layout(view->debug.cont);
    const int32_t debug_y = lv_obj_get_y(view->debug.cont);
    const int32_t debug_h = lv_obj_get_height(view->debug.cont);
    appear_timeline_add(view->anim_timeline, view->debug.cont, anim_set_y,
                        debug_y - (debug_h > 0 ? debug_h : 80), debug_y, ANIM_DEBUG_DELAY);
    appear_timeline_add(view->anim_timeline, view->debug.cont, anim_set_opa, LV_OPA_TRANSP,
                        LV_OPA_COVER, ANIM_DEBUG_DELAY);

    lv_obj_t *inputs[] = {view->entries.btn_welcome, view->entries.btn_clock, view->entries.btn_map,
                          view->entries.btn_system_info, view->entries.btn_settings};
    for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++) {
        lv_obj_t *button = inputs[i];
        if (button == NULL) {
            continue;
        }
        const int32_t x = lv_obj_get_x(button);
        appear_timeline_add(view->anim_timeline, button, anim_set_x, x + 60, x,
                            ANIM_ENTRY_DELAY + (uint32_t)i * ANIM_ENTRY_STEP);
        appear_timeline_add(view->anim_timeline, button, anim_set_opa, LV_OPA_TRANSP, LV_OPA_COVER,
                            ANIM_ENTRY_DELAY + (uint32_t)i * ANIM_ENTRY_STEP);
    }
}

void dialplate_view_create(dialplate_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));

    lv_obj_set_style_bg_color(root, COLOR_BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    hal_display_info_t display;
    hal_display_get_info(&display);
    const bool round = display.is_round != 0;

    debug_panel_create(view, root, round);
    entries_create(view, root, round);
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
