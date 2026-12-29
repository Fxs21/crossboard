/**
 * @file system_infos_view.c
 * @brief SystemInfos view -- focusable card list
 *
 * Each item is a card (220 px wide on rectangular displays, safe-area width
 * on round displays, variable height). The left sidebar (icon area) animates
 * width from the card width to 70 px on focus with overshoot + orange border.
 *
 * Width is driven only by lv_obj_set_width() (a LOCAL style entry) and never
 * by a state style: in LVGL v9 the animation callback's LOCAL width overrides
 * LV_STATE_FOCUSED, so a width transition in the state style would be
 * invisible. The state styles therefore only carry bg/font/border properties.
 */
#include "system_infos_view.h"

#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define ITEM_HEIGHT_MIN        100
#define CARD_WIDTH_RECT        220
#define SIDE_WIDTH_FOCUS       70
#define SIDE_WIDTH_FOCUS_ROUND 96
#define COLOR_ORANGE           lv_color_hex(0xff931e)
#define COLOR_INFO             lv_color_hex(0x999999)
#define BORDER_WIDTH_FOCUS     2
#define FOCUS_ANIM_MS          200
#define INFO_LABEL_GAP         5
#define DATA_LABEL_RECT_OFS    60
#define DATA_LABEL_ROUND_OFS   8
#define ROUND_PAD_DIV          2

typedef struct {
    lv_style_t icon;
    lv_style_t focus;
    lv_style_t info;
    lv_style_t data;
    bool inited;
    bool round;
} system_infos_style_t;

static system_infos_style_t s_style;
static int32_t s_card_width;
static int32_t s_icon_width;
static int32_t s_focus_width;
static bool s_is_round;

static void anim_set_width(void *var, int32_t value)
{
    lv_obj_set_width((lv_obj_t *)var, value);
}

static void style_init(bool round)
{
    if (s_style.inited && s_style.round == round) {
        return;
    }
    s_style.inited = true;
    s_style.round  = round;

    lv_style_init(&s_style.icon);
    lv_style_set_bg_color(&s_style.icon, lv_color_black());
    lv_style_set_bg_opa(&s_style.icon, LV_OPA_COVER);
    lv_style_set_text_font(&s_style.icon,
                           resource_pool_get_font(round ? "bahnschrift_22" : "bahnschrift_17"));
    lv_style_set_text_color(&s_style.icon, lv_color_white());

    lv_style_init(&s_style.focus);
    lv_style_set_border_side(&s_style.focus, LV_BORDER_SIDE_RIGHT);
    lv_style_set_border_width(&s_style.focus, BORDER_WIDTH_FOCUS);
    lv_style_set_border_color(&s_style.focus, COLOR_ORANGE);

    lv_style_init(&s_style.info);
    lv_style_set_text_font(&s_style.info,
                           resource_pool_get_font(round ? "bahnschrift_18" : "bahnschrift_13"));
    lv_style_set_text_color(&s_style.info, COLOR_INFO);

    lv_style_init(&s_style.data);
    lv_style_set_text_font(&s_style.data,
                           resource_pool_get_font(round ? "bahnschrift_18" : "bahnschrift_13"));
    lv_style_set_text_color(&s_style.data, lv_color_white());
}

/* LVGL v9 groups send FOCUSED/DEFOCUSED events but do not set LV_STATE_FOCUSED
 * on the object, so the handler animates the width explicitly and applies the
 * state style itself. */
static void focus_width_animate(lv_obj_t *icon, int32_t target_width)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, icon);
    lv_anim_set_exec_cb(&anim, anim_set_width);
    lv_anim_set_values(&anim, lv_obj_get_width(icon), target_width);
    lv_anim_set_time(&anim, FOCUS_ANIM_MS);
    lv_anim_set_path_cb(&anim, lv_anim_path_overshoot);
    lv_anim_start(&anim);
}

static void on_icon_focus_event(lv_event_t *event)
{
    lv_obj_t *icon       = lv_event_get_current_target(event);
    lv_event_code_t code = lv_event_get_code(event);

    if (code == LV_EVENT_FOCUSED) {
        lv_obj_add_state(icon, LV_STATE_FOCUSED);
        focus_width_animate(icon, s_focus_width);
    } else if (code == LV_EVENT_DEFOCUSED) {
        lv_obj_clear_state(icon, LV_STATE_FOCUSED);
        focus_width_animate(icon, s_icon_width);
    }
}

static lv_obj_t *transparent_obj_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    /* Freeze style refresh while configuring so LVGL does not run a style
     * change for every property set on a freshly created object. */
    lv_obj_enable_style_refresh(false);
    lv_obj_remove_style_all(obj);
    return obj;
}

static void item_create(system_infos_item_t *item, lv_obj_t *parent, const char *name,
                        const char *img_name, const char *info_text)
{
    const lv_img_dsc_t *img_dsc = resource_pool_get_image(img_name);
    if (!img_dsc) {
        return;
    }
    lv_obj_t *cont = transparent_obj_create(parent);
    lv_obj_set_width(cont, s_card_width);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    item->cont = cont;

    lv_obj_t *icon = transparent_obj_create(cont);
    lv_obj_set_width(icon, s_icon_width);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(icon, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_style(icon, &s_style.icon, 0);
    lv_obj_add_style(icon, &s_style.focus, LV_STATE_FOCUSED);
    lv_obj_set_style_align(icon, LV_ALIGN_LEFT_MID, 0);
    lv_obj_set_flex_flow(icon, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(icon, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    item->icon = icon;

    lv_obj_add_event_cb(icon, on_icon_focus_event, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(icon, on_icon_focus_event, LV_EVENT_DEFOCUSED, NULL);

    lv_obj_t *img = lv_img_create(icon);
    lv_obj_enable_style_refresh(false);
    lv_img_set_src(img, img_dsc);

    lv_obj_t *lbl = lv_label_create(icon);
    lv_obj_enable_style_refresh(false);
    lv_label_set_text(lbl, name);

    lbl = lv_label_create(cont);
    lv_obj_enable_style_refresh(false);
    lv_label_set_text(lbl, info_text);
    lv_obj_add_style(lbl, &s_style.info, 0);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, s_focus_width + INFO_LABEL_GAP, 0);
    item->label_info = lbl;

    lbl = lv_label_create(cont);
    lv_obj_enable_style_refresh(false);
    lv_label_set_text(lbl, "--");
    lv_obj_add_style(lbl, &s_style.data, 0);
    if (s_is_round) {
        lv_obj_align(lbl, LV_ALIGN_RIGHT_MID, -DATA_LABEL_ROUND_OFS, 0);
    } else {
        lv_obj_align(lbl, LV_ALIGN_CENTER, DATA_LABEL_RECT_OFS, 0);
    }
    item->label_data = lbl;

    lv_obj_move_foreground(icon);
    lv_obj_enable_style_refresh(true);

    lv_obj_update_layout(item->label_info);
    lv_coord_t height = lv_obj_get_height(item->label_info);
    height            = LV_MAX(height, ITEM_HEIGHT_MIN);
    lv_obj_set_height(cont, height);
    lv_obj_set_height(icon, height);
}

typedef struct {
    const char *name;
    const char *image_name;
    const char *info_text;
} system_infos_item_def_t;

/* Indexed by system_infos_item_id_t. */
static const system_infos_item_def_t s_item_defs[SYSTEM_INFOS_ITEM_COUNT] = {
    [SYSTEM_INFOS_ITEM_SPORT]   = {"Sport", "bicycle", "Total trip\nTotal time\nMax speed"},
    [SYSTEM_INFOS_ITEM_GPS]     = {"GPS", "map_location",
                                   "Latitude\nLongitude\nAltitude\nUTC Time\n\nCourse\nSpeed"},
    [SYSTEM_INFOS_ITEM_MAG]     = {"MAG", "compass", "Compass\nX\nY\nZ"},
    [SYSTEM_INFOS_ITEM_IMU]     = {"IMU", "gyroscope",
                                   "Step\nAx m/s2\nAy m/s2\nAz m/s2\nGx rad/s\nGy rad/s\nGz rad/s"},
    [SYSTEM_INFOS_ITEM_RTC]     = {"RTC", "time_info", "Date\nTime"},
    [SYSTEM_INFOS_ITEM_BATTERY] = {"Battery", "battery_info",
                                   "Power\nStage\nUsage\nVoltage\nUSB\nSystem\nPMU Temp"},
    [SYSTEM_INFOS_ITEM_STORAGE] = {"Storage", "storage", "Status\nSize\nFree\nType\nFS"},
    [SYSTEM_INFOS_ITEM_SYSTEM] =
        {"System", "system_info",
         "Firmware\nProject\nLVGL\nSysTick\nCompiler\nVersion\nBuild\nTime"},
};

void system_infos_view_group_init(system_infos_view_t *view, lv_group_t *group)
{
    if (!group) {
        return;
    }

    /* Remove any stale objects from group (history pollution) */
    lv_group_remove_all_objs(group);

    /* Add items in reverse order (encoder comfort) */
    for (int i = SYSTEM_INFOS_ITEM_COUNT - 1; i >= 0; i--) {
        lv_group_add_obj(group, view->items[i].icon);
    }

    /* Focus the LAST item so that on_will_appear's focus to items[0] (Sport)
     * is a real change and triggers the focus event. */
    lv_group_focus_obj(view->items[SYSTEM_INFOS_ITEM_COUNT - 1].icon);
}

void system_infos_view_group_deinit(system_infos_view_t *view, lv_group_t *group)
{
    if (!group) {
        return;
    }
    for (int i = 0; i < SYSTEM_INFOS_ITEM_COUNT; i++) {
        lv_group_remove_obj(view->items[i].icon);
    }
}

void system_infos_view_create(system_infos_view_t *view, lv_obj_t *root)
{
    hal_display_info_t display;
    hal_display_get_info(&display);
    view->root = root;
    s_is_round = display.is_round != 0;
    style_init(s_is_round);

    s_card_width = s_is_round ? display.safe_width : CARD_WIDTH_RECT;
    if (s_card_width == 0) {
        s_card_width = CARD_WIDTH_RECT;
    }
    s_icon_width  = s_card_width;
    s_focus_width = s_is_round ? SIDE_WIDTH_FOCUS_ROUND : SIDE_WIDTH_FOCUS;

    lv_obj_t *viewport      = root;
    int32_t viewport_height = LV_VER_RES;
    if (s_is_round) {
        viewport_height = display.safe_height;
        viewport        = lv_obj_create(root);
        lv_obj_remove_style_all(viewport);
        lv_obj_set_size(viewport, display.safe_width, display.safe_height);
        lv_obj_center(viewport);
    }
    view->viewport = viewport;

    lv_obj_set_style_pad_ver(viewport, (viewport_height - ITEM_HEIGHT_MIN) / ROUND_PAD_DIV, 0);
    lv_obj_set_flex_flow(viewport, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(viewport, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);

    for (int i = 0; i < SYSTEM_INFOS_ITEM_COUNT; i++) {
        const system_infos_item_def_t *def = &s_item_defs[i];
        item_create(&view->items[i], viewport, def->name, def->image_name, def->info_text);
    }
}

void system_infos_view_delete(system_infos_view_t *view)
{
    for (int i = 0; i < SYSTEM_INFOS_ITEM_COUNT; i++) {
        lv_obj_delete(view->items[i].cont);
    }
    if (view->viewport != NULL && view->viewport != view->root) {
        lv_obj_delete(view->viewport);
    }
    memset(view, 0, sizeof(*view));
}

void system_infos_view_set_data(system_infos_item_t *item, const char *data)
{
    lv_label_set_text(item->label_data, data);
}
