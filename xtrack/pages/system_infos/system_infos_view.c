/**
 * @file  system_infos_view.c
 * @brief SystemInfos view -- fixed outer icon ring with a centre detail panel
 *
 * The screen is static around the edges: eight icon buttons sit on a thin ring
 * near the bezel (Battery at 12 o'clock, then clockwise). Tapping an icon
 * selects it; the centre panel rebuilds to show only that subsystem. Swipes
 * are captured by a transparent layer underneath the icon ring, so they work
 * anywhere in the centre without stealing icon taps.
 */
#include "system_infos_view.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_BG       lv_color_hex(0x000000)
#define COLOR_WHITE    lv_color_hex(0xFFFFFF)
#define COLOR_MUTED    lv_color_hex(0x9A9A9A)
#define COLOR_LABEL    lv_color_hex(0x6E6E6E)
#define COLOR_DIM      lv_color_hex(0x4A4A4A)
#define COLOR_ACCENT   lv_color_hex(0xFF931E)
#define COLOR_TRACK    lv_color_hex(0x242424)
#define COLOR_RINGLINE lv_color_hex(0x242424)
#define COLOR_INACTIVE lv_color_hex(0x555555)

#define ICON_COUNT SYSTEM_INFOS_PAGE_COUNT

#define GESTURE_MIN_PX     60
#define GESTURE_FLICK_PX   45
#define GESTURE_FLICK_MS   350u
#define GESTURE_RECENT_MS  100u
#define GESTURE_AXIS_RATIO 1.8f

/* Geometry is authored for the 466 px round Aura (round_* values) and for the
 * 320 px high stage of the rectangular simulator (rect_* values). Each pair is
 * scaled by view->scale (1.0 on both reference targets). */
#define RING_CX 233
#define RING_CY 233

#define RING_TRACK_R  188
#define RING_BUTTON_R 52

#define RING_ARC_R 50
#define RING_ARC_W 7
#define RING_ARC_Y 158

#define CLOCK_TIME_Y    128
#define CLOCK_MONT_FONT 48
#define CLOCK_BAR_Y     224
#define CLOCK_BAR_W     140
#define CLOCK_BAR_H     3
#define CLOCK_BAR_MIN   10

#define TEXT_Y         124
#define TEXT_MONT_FONT 36
#define TEXT_CAPTION_Y 176

#define NUMBER_Y         126
#define NUMBER_UNIT_Y    180
#define NUMBER_CAPTION_Y 208

#define ROSE_R         46
#define ROSE_CY        158
#define ROSE_HEADING_Y 206
#define ROSE_CAPTION_Y 240

#define BUBBLE_R         38
#define BUBBLE_CY        146
#define BUBBLE_CAPTION_Y 190
#define BUBBLE_SIZE      16
#define BUBBLE_RANGE     28

static const char *const s_icons[ICON_COUNT] = {
    "battery_info", "clock",   "storage",   "system_info",
    "map_location", "compass", "gyroscope", "bicycle",
};

static const lv_font_t *font_pair(const system_infos_view_t *view, const char *round_name,
                                  const char *rect_name)
{
    const lv_font_t *font = resource_pool_get_font(view->round ? round_name : rect_name);
    return font != NULL ? font : LV_FONT_DEFAULT;
}

/** Scale a design value: round_px at 466 refinement, rect_px at 320 refinement. */
static int32_t px(const system_infos_view_t *view, int32_t round_px, int32_t rect_px)
{
    return (int32_t)lroundf((float)(view->round ? round_px : rect_px) * view->scale);
}

static lv_obj_t *box_create(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                            lv_color_t color, lv_opa_t opa, int32_t radius)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, w, h);
    lv_obj_set_style_radius(box, radius, 0);
    lv_obj_set_style_bg_color(box, color, 0);
    lv_obj_set_style_bg_opa(box, opa, 0);
    return box;
}

static lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color,
                              const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, 0);
    lv_label_set_text(label, text != NULL ? text : "");
    return label;
}

static void set_text(lv_obj_t *label, const char *text)
{
    if (label != NULL) {
        lv_label_set_text(label, text != NULL ? text : "");
    }
}

/* ------------------------------------------------------------------ */
/* Gesture layer and icon buttons                                      */
/* ------------------------------------------------------------------ */

static void on_gesture_event(lv_event_t *event)
{
    system_infos_view_t *view = lv_event_get_user_data(event);
    if (view == NULL) {
        return;
    }
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *indev          = lv_indev_active();
    if (indev == NULL) {
        indev = lv_event_get_indev(event);
    }
    if (indev == NULL) {
        view->gesture_state.press_valid = false;
        return;
    }
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    const uint32_t now = lv_tick_get();

    if (code == LV_EVENT_PRESSED) {
        view->gesture_state.press_valid    = true;
        view->gesture_state.press_point    = point;
        view->gesture_state.last_point     = point;
        view->gesture_state.press_tick     = now;
        view->gesture_state.last_move_tick = now;
        return;
    }
    if (code == LV_EVENT_PRESSING) {
        if (view->gesture_state.press_valid && (point.x != view->gesture_state.last_point.x ||
                                                point.y != view->gesture_state.last_point.y)) {
            view->gesture_state.last_point     = point;
            view->gesture_state.last_move_tick = now;
        }
        return;
    }
    if (code == LV_EVENT_PRESS_LOST) {
        view->gesture_state.press_valid = false;
        return;
    }
    if (code != LV_EVENT_RELEASED || !view->gesture_state.press_valid) {
        return;
    }
    view->gesture_state.press_valid = false;

    const int32_t dx     = point.x - view->gesture_state.press_point.x;
    const int32_t dy     = point.y - view->gesture_state.press_point.y;
    const int32_t adx    = dx < 0 ? -dx : dx;
    const int32_t ady    = dy < 0 ? -dy : dy;
    const int32_t max_d  = adx > ady ? adx : ady;
    const uint32_t dur   = (uint32_t)(now - view->gesture_state.press_tick);
    const uint32_t since = (uint32_t)(now - view->gesture_state.last_move_tick);
    const bool regular   = max_d >= GESTURE_MIN_PX;
    const bool flick =
        max_d >= GESTURE_FLICK_PX && dur <= GESTURE_FLICK_MS && since <= GESTURE_RECENT_MS;
    if (!regular && !flick) {
        return;
    }
    if ((float)adx > (float)ady * GESTURE_AXIS_RATIO) {
        if (view->on_gesture != NULL) {
            view->on_gesture(view->user_ctx,
                             dx < 0 ? SYSTEM_INFOS_GESTURE_NEXT : SYSTEM_INFOS_GESTURE_PREV);
        }
    } else if ((float)ady > (float)adx * GESTURE_AXIS_RATIO && dy < 0) {
        if (view->on_gesture != NULL) {
            view->on_gesture(view->user_ctx, SYSTEM_INFOS_GESTURE_BACK);
        }
    }
}

static void on_icon_clicked(lv_event_t *event)
{
    system_infos_view_t *view = lv_event_get_user_data(event);
    if (view == NULL || view->on_icon == NULL) {
        return;
    }
    lv_obj_t *button = lv_event_get_current_target(event);
    const int index  = (int)(intptr_t)lv_obj_get_user_data(button);
    if (index >= 0 && index < ICON_COUNT) {
        view->on_icon(view->user_ctx, index);
    }
}

static float ease_out_cubic(float t)
{
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    const float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

/**
 * Place all eight buttons for ring rotation `rot_deg`: the clockwise visual
 * angle (degrees from the top slot) of item 0. Item i therefore sits at
 * rot_deg + i*45. The item nearest the top slot is enlarged and orange; the
 * others stay upright (we move the button, never rotate the image), shrink
 * and dim.
 */
/* One-time-per-switch styling: background, border, recolor and paint order.
 * These invalidate the buttons, so they must NOT run on every animation frame. */
static void ring_apply_styles(system_infos_view_t *view)
{
    const int32_t active = px(view, SYSTEM_INFOS_RING_ACTIVE_ROUND, SYSTEM_INFOS_RING_ACTIVE_RECT);
    const int32_t idle   = px(view, SYSTEM_INFOS_RING_IDLE_ROUND, SYSTEM_INFOS_RING_IDLE_RECT);
    const int32_t hot    = SYSTEM_INFOS_RING_HOT_MIN;
    for (int i = 0; i < ICON_COUNT; ++i) {
        lv_obj_t *btn  = view->buttons[i];
        lv_obj_t *icon = view->button_icons[i];
        if (btn == NULL || icon == NULL) {
            continue;
        }
        const bool focused      = i == view->page;
        const int32_t size      = focused ? active : idle;
        const int32_t hot_extra = hot > size ? (hot - size) / 2 : 0;
        lv_obj_set_size(btn, size, size);
        lv_obj_set_ext_click_area(btn, hot_extra);
        lv_obj_set_style_image_recolor(icon, focused ? COLOR_ACCENT : COLOR_INACTIVE, 0);
        lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
        /* Fixed art scale: active = 1.0, idle = idle/active. */
        const float ratio = (float)size / (float)active;
        lv_image_set_scale(icon, (uint32_t)lroundf(ratio * (float)LV_SCALE_NONE));
    }
}

static void ring_apply_angle(system_infos_view_t *view, float rot_deg)
{
    const int32_t stage  = view->stage_size;
    const float radius   = (float)px(view, SYSTEM_INFOS_RING_R_ROUND, SYSTEM_INFOS_RING_R_RECT);
    const int32_t active = px(view, SYSTEM_INFOS_RING_ACTIVE_ROUND, SYSTEM_INFOS_RING_ACTIVE_RECT);
    const int32_t idle   = px(view, SYSTEM_INFOS_RING_IDLE_ROUND, SYSTEM_INFOS_RING_IDLE_RECT);
    const float cx       = (float)stage / 2.0f;
    const float cy       = (float)stage / 2.0f;

    for (int i = 0; i < ICON_COUNT; ++i) {
        lv_obj_t *btn  = view->buttons[i];
        lv_obj_t *icon = view->button_icons[i];
        if (btn == NULL || icon == NULL) {
            continue;
        }
        const float item_deg = rot_deg + (float)i * 45.0f;
        const float item_rad = item_deg * 3.14159265f / 180.0f;
        const int32_t px_c   = (int32_t)lroundf(cx + sinf(item_rad) * radius);
        const int32_t py_c   = (int32_t)lroundf(cy - cosf(item_rad) * radius);

        /* Angular distance to the top slot in [-180, 180]. */
        float degs = fmodf(item_deg, 360.0f);
        if (degs > 180.0f) {
            degs -= 360.0f;
        }
        if (degs < -180.0f) {
            degs += 360.0f;
        }
        /* The chosen page is the only one that grows: at rest it sits at the
         * top slot full-size, and while travelling it keeps a moderate size so
         * the outgoing neighbour cannot look selected at the same time. The
         * other seven stay at the compact idle size and dim colour. */
        /* Only the position changes per frame. Size, colour, image scale and
         * click area were fixed once in ring_apply_styles() at switch start,
         * so the ring emits no style/layout invalidation during the rotation. */
        const int32_t size = (i == view->page) ? active : idle;
        lv_obj_set_pos(btn, px_c - size / 2, py_c - size / 2);
    }
}

static void create_icon_ring(system_infos_view_t *view)
{
    const int32_t radius = px(view, SYSTEM_INFOS_RING_R_ROUND, SYSTEM_INFOS_RING_R_RECT);
    (void)radius;

    for (int i = 0; i < ICON_COUNT; ++i) {
        lv_obj_t *btn = lv_obj_create(view->stage);
        lv_obj_remove_style_all(btn);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_set_user_data(btn, (void *)(intptr_t)i);
        lv_obj_add_event_cb(btn, on_icon_clicked, LV_EVENT_CLICKED, view);

        lv_obj_t *icon          = lv_image_create(btn);
        const lv_img_dsc_t *img = resource_pool_get_image(s_icons[i]);
        if (img != NULL) {
            lv_image_set_src(icon, img);
            view->button_icon_w[i] = img->header.w;
            view->button_icon_h[i] = img->header.h;
        }
        lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_center(icon);

        view->buttons[i]      = btn;
        view->button_icons[i] = icon;
    }
    view->ring_page       = view->page;
    view->ring_anim.angle = 0.0f;
    ring_apply_styles(view);
    ring_apply_angle(view, 0.0f);
}

/** Animate the ring so the selected page rotates into the top slot. */
static void ring_start_rotation(system_infos_view_t *view, int from_page, int to_page)
{
    if (from_page == to_page) {
        return;
    }
    /* rot_deg is the clockwise angle of item 0. Showing page p at the top
     * means rot_deg ≡ -p*45 (mod 360). Pick the equivalent target nearest to
     * the current rotation: a tap turns the shortest way; next/prev mean +/-45. */
    const float raw_target = -(float)to_page * 45.0f;
    float delta            = fmodf(raw_target - view->ring_anim.angle, 360.0f);
    if (delta > 180.0f) {
        delta -= 360.0f;
    }
    if (delta < -180.0f) {
        delta += 360.0f;
    }
    view->ring_anim.angle_from = view->ring_anim.angle;
    view->ring_anim.angle_to   = view->ring_anim.angle + delta;
    view->ring_anim.from_index = from_page;
    view->ring_anim.to_index   = to_page;
    view->ring_anim.start_tick = lv_tick_get();
    view->ring_anim.animating  = true;
}

/* ------------------------------------------------------------------ */
/* Centre panel builders                                               */
/* ------------------------------------------------------------------ */

static void page_delete_cb(lv_event_t *event)
{
    system_infos_view_t *view = lv_event_get_user_data(event);
    if (view != NULL) {
        memset(&view->active, 0, sizeof(view->active));
    }
}

static void make_title(lv_obj_t *layer, system_infos_view_t *view,
                       const system_infos_page_data_t *data)
{
    lv_obj_t *title = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                   COLOR_ACCENT, data->title);
    lv_obj_set_style_text_letter_space(title, view->round ? 3 : 1, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, px(view, 80, 60));
}

static lv_obj_t *make_arc(lv_obj_t *layer, system_infos_view_t *view)
{
    const int32_t radius = px(view, RING_ARC_R, 30);
    const int32_t width  = px(view, RING_ARC_W, 4);
    const int32_t size   = radius * 2;
    lv_obj_t *arc        = lv_arc_create(layer);
    lv_obj_remove_style_all(arc);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(arc, size, size);
    lv_obj_set_pos(arc, (view->stage_size - size) / 2, px(view, RING_ARC_Y, 106) - radius);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, 0);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, COLOR_TRACK, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, COLOR_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    return arc;
}

static void make_compass(lv_obj_t *layer, system_infos_view_t *view)
{
    const int32_t radius = px(view, ROSE_R, 30);
    const int32_t size   = radius * 2;
    const int32_t cy     = px(view, ROSE_CY, 108);
    lv_obj_t *cont       = box_create(layer, (view->stage_size - size) / 2, cy - radius, size, size,
                                      COLOR_BG, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);

    lv_obj_t *track = box_create(cont, 0, 0, size, size, COLOR_BG, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(track, view->round ? 2 : 1, 0);
    lv_obj_set_style_border_color(track, COLOR_RINGLINE, 0);
    lv_obj_set_style_border_opa(track, LV_OPA_COVER, 0);

    const lv_font_t *dir_font        = font_pair(view, "bahnschrift_18", "bahnschrift_13");
    static const char *const dirs[4] = {"N", "E", "S", "W"};
    static const int32_t dx[4]       = {0, 1, 0, -1};
    static const int32_t dy[4]       = {-1, 0, 1, 0};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *d = label_create(cont, dir_font, i == 0 ? COLOR_ACCENT : COLOR_MUTED, dirs[i]);
        const int32_t off = px(view, ROSE_R - 13, 13);
        lv_obj_align(d, LV_ALIGN_CENTER, dx[i] * off, dy[i] * off);
    }
    for (int i = 0; i < 4; ++i) {
        const int32_t off = px(view, ROSE_R - 7, 17);
        const int32_t dot = px(view, 3, 2);
        lv_obj_t *tick    = box_create(cont, 0, 0, dot, dot, COLOR_DIM, LV_OPA_COVER, dot / 2);
        lv_obj_align(tick, LV_ALIGN_CENTER, (int32_t)lroundf(0.7071f * off),
                     -(int32_t)lroundf(0.7071f * off));
        if (i == 1) {
            lv_obj_align(tick, LV_ALIGN_CENTER, (int32_t)lroundf(0.7071f * off),
                         (int32_t)lroundf(0.7071f * off));
        } else if (i == 2) {
            lv_obj_align(tick, LV_ALIGN_CENTER, -(int32_t)lroundf(0.7071f * off),
                         (int32_t)lroundf(0.7071f * off));
        } else if (i == 3) {
            lv_obj_align(tick, LV_ALIGN_CENTER, -(int32_t)lroundf(0.7071f * off),
                         -(int32_t)lroundf(0.7071f * off));
        }
    }

    const lv_img_dsc_t *arrow_img = resource_pool_get_image("gps_arrow_default");
    if (arrow_img != NULL) {
        lv_obj_t *needle = lv_image_create(cont);
        lv_image_set_src(needle, arrow_img);
        lv_obj_clear_flag(needle, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_image_recolor(needle, COLOR_ACCENT, 0);
        lv_obj_set_style_image_recolor_opa(needle, LV_OPA_COVER, 0);
        const int32_t target = px(view, 30, 20);
        const uint32_t largest =
            arrow_img->header.w > arrow_img->header.h ? arrow_img->header.w : arrow_img->header.h;
        lv_image_set_scale(needle,
                           (uint32_t)((target * LV_SCALE_NONE) / (largest > 0 ? largest : 1)));
        lv_image_set_pivot(needle, arrow_img->header.w / 2, arrow_img->header.h / 2);
        lv_obj_align(needle, LV_ALIGN_CENTER, 0, 0);
        view->active.compass_arrow = needle;
    }
    const int32_t cap = px(view, 8, 5);
    box_create(cont, size / 2 - cap / 2, size / 2 - cap / 2, cap, cap, COLOR_WHITE, LV_OPA_COVER,
               LV_RADIUS_CIRCLE);
}

static void make_attitude(lv_obj_t *layer, system_infos_view_t *view)
{
    const int32_t radius = px(view, BUBBLE_R, 22);
    const int32_t size   = radius * 2;
    const int32_t cy     = px(view, BUBBLE_CY, 94);
    lv_obj_t *cont       = box_create(layer, (view->stage_size - size) / 2, cy - radius, size, size,
                                      COLOR_BG, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);
    lv_obj_t *track = box_create(cont, 0, 0, size, size, COLOR_BG, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(track, view->round ? 2 : 1, 0);
    lv_obj_set_style_border_color(track, COLOR_RINGLINE, 0);
    lv_obj_set_style_border_opa(track, LV_OPA_COVER, 0);

    const int32_t inset = px(view, 8, 4);
    box_create(cont, inset, size / 2 - 1, size - inset * 2, 2, COLOR_DIM, LV_OPA_50, 0);
    box_create(cont, size / 2 - 1, inset, 2, size - inset * 2, COLOR_DIM, LV_OPA_30, 0);

    const int32_t bubble = px(view, BUBBLE_SIZE, 10);
    lv_obj_t *dot = box_create(cont, size / 2 - bubble / 2, size / 2 - bubble / 2, bubble, bubble,
                               COLOR_ACCENT, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    const int32_t border = view->round ? 2 : 1;
    lv_obj_set_style_border_width(dot, border, 0);
    lv_obj_set_style_border_color(dot, COLOR_WHITE, 0);
    lv_obj_set_style_border_opa(dot, LV_OPA_80, 0);
    view->active.att_bubble = dot;
}

static void build_rows(lv_obj_t *layer, system_infos_view_t *view,
                       const system_infos_page_data_t *data, int32_t first_y, int32_t step)
{
    const lv_font_t *font = font_pair(view, "bahnschrift_18", "bahnschrift_13");
    const int32_t row_w   = px(view, 214, 168);
    const int32_t row_h   = px(view, 20, 14);
    const int32_t value_w = px(view, 150, 92);
    int32_t y             = first_y;
    for (int i = 0; i < SYSTEM_INFOS_ROW_COUNT; ++i) {
        if (data->labels[i] == NULL || data->labels[i][0] == '\0') {
            continue;
        }
        lv_obj_t *row = box_create(layer, (view->stage_size - row_w) / 2, y, row_w, row_h, COLOR_BG,
                                   LV_OPA_TRANSP, 0);
        lv_obj_t *lbl = label_create(row, font, COLOR_LABEL, data->labels[i]);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t *val = label_create(row, font, COLOR_WHITE, data->values[i]);
        lv_obj_set_width(val, value_w);
        lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(val, LV_LABEL_LONG_DOT);
        lv_obj_align(val, LV_ALIGN_RIGHT_MID, 0, 0);
        view->active.row_value[i] = val;
        y += step;
    }
}

static void build_page(system_infos_view_t *view, const system_infos_page_data_t *data)
{
    if (view->page_layer != NULL) {
        lv_obj_delete(view->page_layer);
        view->page_layer = NULL;
    }
    memset(&view->active, 0, sizeof(view->active));
    view->hero_kind = data != NULL ? data->hero_kind : SYSTEM_INFOS_HERO_TEXT;

    lv_obj_t *layer = lv_obj_create(view->stage);
    lv_obj_remove_style_all(layer);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(layer, view->stage_size, view->stage_size);
    lv_obj_set_pos(layer, 0, 0);
    lv_obj_set_style_bg_opa(layer, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(layer, page_delete_cb, LV_EVENT_DELETE, view);
    view->page_layer = layer;
    /* z-order: 0 = decorative ring, 1 = centre page, 2..9 = outer icons. */
    lv_obj_move_to_index(layer, 1);
    view->content_present = data != NULL;
    if (data == NULL) {
        return;
    }

    const bool is_round = view->round;
    make_title(layer, view, data);

    const system_infos_hero_kind_t kind = view->hero_kind;
    if (kind == SYSTEM_INFOS_HERO_RING) {
        view->active.hero_arc       = make_arc(layer, view);
        const bool storage          = view->page == SYSTEM_INFOS_PAGE_STORAGE;
        const lv_font_t *value_font = NULL;
        if (is_round) {
            value_font = storage ? &lv_font_montserrat_24 : &lv_font_montserrat_32;
        } else {
            value_font = storage ? &lv_font_montserrat_24 : &lv_font_montserrat_28;
        }
        lv_obj_t *value = label_create(layer, value_font, COLOR_WHITE, data->hero_value);
        lv_obj_align(value, LV_ALIGN_TOP_MID, 0,
                     px(view, storage ? RING_ARC_Y - 20 : RING_ARC_Y - 24, 92));
        view->active.hero_value = value;

        lv_obj_t *unit = label_create(layer, font_pair(view, "bahnschrift_17", "bahnschrift_13"),
                                      COLOR_ACCENT, data->hero_unit);
        lv_obj_align(unit, LV_ALIGN_TOP_MID, 0, px(view, RING_ARC_Y + 18, 116));
        view->active.hero_unit = unit;

        lv_obj_t *caption = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                         COLOR_MUTED, data->hero_caption);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, px(view, RING_ARC_Y + 54, 136));
        view->active.hero_caption = caption;
        build_rows(layer, view, data, px(view, 236, 152), px(view, 20, 15));
    } else if (kind == SYSTEM_INFOS_HERO_CLOCK) {
        const lv_font_t *time_font = is_round ? &lv_font_montserrat_48 : &lv_font_montserrat_32;
        lv_obj_t *value            = label_create(layer, time_font, COLOR_WHITE, data->clock_time);
        lv_obj_align(value, LV_ALIGN_TOP_MID, 0, px(view, CLOCK_TIME_Y, 80));
        view->active.hero_value = value;

        lv_obj_t *date = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                      COLOR_MUTED, data->clock_date);
        lv_obj_align(date, LV_ALIGN_TOP_MID, 0, px(view, CLOCK_TIME_Y + 64, 110));
        view->active.hero_caption = date;

        const int32_t track_w = px(view, CLOCK_BAR_W, 86);
        const int32_t bar_h   = px(view, CLOCK_BAR_H, 2);
        lv_obj_t *track =
            box_create(layer, (view->stage_size - track_w) / 2, px(view, CLOCK_BAR_Y, 126), track_w,
                       bar_h, COLOR_TRACK, LV_OPA_COVER, bar_h / 2);
        lv_obj_t *fill = box_create(layer, 0, 0, px(view, CLOCK_BAR_MIN, 7), bar_h, COLOR_ACCENT,
                                    LV_OPA_COVER, bar_h / 2);
        lv_obj_align_to(fill, track, LV_ALIGN_LEFT_MID, 0, 0);
        view->active.hero_arc = fill;
        build_rows(layer, view, data, px(view, 250, 142), px(view, 20, 15));
    } else if (kind == SYSTEM_INFOS_HERO_TEXT) {
        const lv_font_t *value_font = is_round ? &lv_font_montserrat_36 : &lv_font_montserrat_24;
        lv_obj_t *value = label_create(layer, value_font, COLOR_WHITE, data->hero_value);
        lv_obj_align(value, LV_ALIGN_TOP_MID, 0, px(view, TEXT_Y, 78));
        view->active.hero_value = value;

        lv_obj_t *caption = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                         COLOR_ACCENT, data->hero_caption);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, px(view, TEXT_CAPTION_Y, 102));
        view->active.hero_caption = caption;
        build_rows(layer, view, data, px(view, 210, 120), px(view, 20, 15));
    } else if (kind == SYSTEM_INFOS_HERO_NUMBER) {
        const lv_font_t *value_font = is_round ? resource_pool_get_font("bahnschrift_65")
                                               : resource_pool_get_font("bahnschrift_32");
        lv_obj_t *value = label_create(layer, value_font, COLOR_WHITE, data->hero_value);
        lv_obj_align(value, LV_ALIGN_TOP_MID, 0, px(view, NUMBER_Y, 78));
        view->active.hero_value = value;

        lv_obj_t *unit = label_create(layer, font_pair(view, "bahnschrift_22", "bahnschrift_17"),
                                      COLOR_ACCENT, data->hero_unit);
        lv_obj_align(unit, LV_ALIGN_TOP_MID, 0, px(view, NUMBER_UNIT_Y, 104));
        view->active.hero_unit = unit;

        lv_obj_t *caption = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                         COLOR_MUTED, data->hero_caption);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, px(view, NUMBER_CAPTION_Y, 122));
        view->active.hero_caption = caption;
        build_rows(layer, view, data, px(view, 238, 136), px(view, 20, 15));
    } else if (kind == SYSTEM_INFOS_HERO_COMPASS) {
        make_compass(layer, view);
        const lv_font_t *value_font = is_round ? resource_pool_get_font("bahnschrift_44")
                                               : resource_pool_get_font("bahnschrift_24");
        if (value_font == NULL) {
            value_font = is_round ? &lv_font_montserrat_32 : &lv_font_montserrat_20;
        }
        lv_obj_t *value = label_create(layer, value_font, COLOR_WHITE, data->hero_value);
        lv_obj_align(value, LV_ALIGN_TOP_MID, 0, px(view, ROSE_HEADING_Y, 136));
        view->active.hero_value = value;

        lv_obj_t *caption = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                         COLOR_ACCENT, data->hero_caption);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, px(view, ROSE_CAPTION_Y, 154));
        view->active.hero_caption = caption;
        build_rows(layer, view, data, px(view, 264, 170), px(view, 20, 15));
    } else { /* SYSTEM_INFOS_HERO_ATTITUDE */
        make_attitude(layer, view);
        lv_obj_t *caption = label_create(layer, font_pair(view, "bahnschrift_18", "bahnschrift_13"),
                                         COLOR_MUTED, data->hero_caption);
        lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, px(view, BUBBLE_CAPTION_Y, 110));
        view->active.hero_caption = caption;
        build_rows(layer, view, data, px(view, 214, 126), px(view, 20, 15));
    }
}

/* ------------------------------------------------------------------ */
/* Data application and animation                                      */
/* ------------------------------------------------------------------ */

static void apply_data(system_infos_view_t *view, const system_infos_page_data_t *data)
{
    if (data == NULL || view == NULL) {
        return;
    }
    const system_infos_hero_kind_t kind = view->hero_kind;
    if (kind == SYSTEM_INFOS_HERO_CLOCK) {
        set_text(view->active.hero_value, data->clock_time);
        set_text(view->active.hero_caption, data->clock_date);
        if (view->active.hero_arc != NULL) {
            const int32_t track_w = px(view, CLOCK_BAR_W, 96);
            const int32_t min_w   = px(view, CLOCK_BAR_MIN, 7);
            int32_t sec           = data->clock_second;
            if (sec < 0) {
                sec = 0;
            }
            if (sec > 60) {
                sec = 60;
            }
            lv_obj_set_width(view->active.hero_arc, min_w + (track_w - min_w) * sec / 60);
        }
    } else if (kind == SYSTEM_INFOS_HERO_ATTITUDE) {
        set_text(view->active.hero_caption, data->hero_caption);
        if (view->active.att_bubble != NULL) {
            int32_t bx    = 0;
            int32_t by    = 0;
            const float g = sqrtf(data->att_x * data->att_x + data->att_y * data->att_y +
                                  data->att_z * data->att_z);
            if (data->attitude_valid && g > 0.1f) {
                const int32_t range = px(view, BUBBLE_RANGE, 15);
                bx                  = (int32_t)lroundf((data->att_x / g) * (float)range);
                by                  = (int32_t)lroundf((data->att_y / g) * (float)range);
            }
            lv_obj_align(view->active.att_bubble, LV_ALIGN_CENTER, bx, by);
            lv_obj_set_style_bg_color(view->active.att_bubble,
                                      data->attitude_valid ? COLOR_ACCENT : COLOR_DIM, 0);
        }
    } else if (kind == SYSTEM_INFOS_HERO_COMPASS) {
        set_text(view->active.hero_value, data->hero_value);
        set_text(view->active.hero_caption, data->hero_caption);
        if (view->active.compass_arrow != NULL) {
            lv_obj_set_style_image_recolor(view->active.compass_arrow,
                                           data->compass_valid ? COLOR_ACCENT : COLOR_DIM, 0);
            lv_image_set_rotation(view->active.compass_arrow,
                                  data->compass_valid ? (int32_t)lroundf(data->compass_deg * 10.0f)
                                                      : 0);
        }
    } else if (kind == SYSTEM_INFOS_HERO_RING) {
        set_text(view->active.hero_value, data->hero_value);
        set_text(view->active.hero_unit, data->hero_unit);
        set_text(view->active.hero_caption, data->hero_caption);
        const int32_t target = data->ring_valid ? data->ring_value : 0;
        if (view->ring_valid != data->ring_valid || view->ring_target != target) {
            view->ring_valid  = data->ring_valid;
            view->ring_target = target < 0 ? 0 : (target > 100 ? 100 : target);
        }
        if (view->active.hero_arc != NULL) {
            lv_obj_set_style_arc_color(view->active.hero_arc,
                                       data->ring_valid ? COLOR_ACCENT : COLOR_TRACK,
                                       LV_PART_INDICATOR);
            int32_t arc_value = (int32_t)lroundf(view->ring_display);
            if (arc_value > 99) {
                arc_value = 99;
            }
            lv_arc_set_value(view->active.hero_arc, arc_value);
        }
    } else {
        set_text(view->active.hero_value, data->hero_value);
        set_text(view->active.hero_unit, data->hero_unit);
        set_text(view->active.hero_caption, data->hero_caption);
    }

    for (int i = 0; i < SYSTEM_INFOS_ROW_COUNT; ++i) {
        if (view->active.row_value[i] != NULL) {
            set_text(view->active.row_value[i], data->values[i]);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void system_infos_view_create(system_infos_view_t *view, lv_obj_t *root,
                              system_infos_gesture_cb_t on_gesture, system_infos_icon_cb_t on_icon,
                              void *user_ctx)
{
    if (view == NULL || root == NULL) {
        return;
    }
    memset(view, 0, sizeof(*view));
    view->root       = root;
    view->on_gesture = on_gesture;
    view->on_icon    = on_icon;
    view->user_ctx   = user_ctx;

    hal_display_info_t display;
    memset(&display, 0, sizeof(display));
    hal_display_get_info(&display);
    const int32_t width  = display.width > 0 ? display.width : 466;
    const int32_t height = display.height > 0 ? display.height : 466;
    view->round          = display.is_round != 0;
    view->stage_size     = width < height ? width : height;
    if (view->stage_size < 120) {
        view->stage_size = width < height ? (width > 0 ? width : 466) : height;
    }
    view->scale        = (float)view->stage_size / (float)(view->round ? 466 : 320);
    view->ring_valid   = false;
    view->ring_target  = 0;
    view->ring_display = 0.0f;

    lv_obj_set_style_bg_color(root, COLOR_BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    /* Gesture layer first, so it sits underneath the stage and icon buttons:
     * centre-area touches reach it, icon buttons on top keep receiving clicks. */
    view->gesture = lv_obj_create(root);
    lv_obj_remove_style_all(view->gesture);
    lv_obj_clear_flag(view->gesture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(view->gesture, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(view->gesture, width, height);
    lv_obj_set_pos(view->gesture, 0, 0);
    lv_obj_set_style_bg_opa(view->gesture, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(view->gesture, on_gesture_event, LV_EVENT_PRESSED, view);
    lv_obj_add_event_cb(view->gesture, on_gesture_event, LV_EVENT_PRESSING, view);
    lv_obj_add_event_cb(view->gesture, on_gesture_event, LV_EVENT_PRESS_LOST, view);
    lv_obj_add_event_cb(view->gesture, on_gesture_event, LV_EVENT_RELEASED, view);

    view->stage = lv_obj_create(root);
    lv_obj_remove_style_all(view->stage);
    lv_obj_clear_flag(view->stage, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(view->stage, view->stage_size, view->stage_size);
    lv_obj_set_pos(view->stage, (width - view->stage_size) / 2, (height - view->stage_size) / 2);
    lv_obj_set_style_bg_opa(view->stage, LV_OPA_TRANSP, 0);

    /* Thin decorative track under the icon buttons; the pixels are well inside
     * the visible circle, mark it as background so the conservative bounding
     * box round-clip check does not treat its corners as content. */
    const int32_t ring_r = px(view, SYSTEM_INFOS_RING_R_ROUND, SYSTEM_INFOS_RING_R_RECT);
    lv_obj_t *track      = box_create(view->stage, (view->stage_size - ring_r * 2) / 2,
                                      (view->stage_size - ring_r * 2) / 2, ring_r * 2, ring_r * 2,
                                      COLOR_BG, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(track, 1, 0);
    lv_obj_set_style_border_color(track, COLOR_RINGLINE, 0);
    lv_obj_set_style_border_opa(track, LV_OPA_COVER, 0);
    lv_obj_add_flag(track, LV_OBJ_FLAG_USER_1);

    view->page_layer = NULL;
    build_page(view, NULL);
    view->page      = SYSTEM_INFOS_PAGE_BATTERY;
    view->ring_page = view->page;
    create_icon_ring(view);
}

void system_infos_view_delete(system_infos_view_t *view)
{
    if (view == NULL) {
        return;
    }
    memset(view, 0, sizeof(*view));
}

int system_infos_view_set_page(system_infos_view_t *view, int index,
                               const system_infos_page_data_t *data)
{
    if (view == NULL) {
        return -1;
    }
    const int count = SYSTEM_INFOS_PAGE_COUNT;
    index %= count;
    if (index < 0) {
        index += count;
    }
    /* While the ring is turning, ignore further switch requests so a moving
     * icon cannot be mistaken for a different target. */
    if (view->ring_anim.animating) {
        return view->page;
    }
    const int previous = view->ring_page;
    /* Switching while a fade is running simply redirects the pending page. */
    if (view->content_present && data != NULL) {
        view->page      = index;
        view->ring_page = index;
        ring_apply_styles(view);
        ring_start_rotation(view, previous, index);
        /* Rebuild the centre immediately; only the hero text fades in. Avoid
         * changing opacity on >32 separate widgets in one frame: LVGL's
         * invalid-area buffer (LV_INV_BUF_SIZE=32) would overflow and fall
         * back to a full-screen repaint on every frame. */
        view->ring_valid   = false;
        view->ring_target  = 0;
        view->ring_display = 0.0f;
        build_page(view, data);
        apply_data(view, data);
        view->switch_anim.active     = true;
        view->switch_anim.start_tick = lv_tick_get();
        if (view->active.hero_value != NULL) {
            lv_obj_set_style_opa(view->active.hero_value, LV_OPA_TRANSP, 0);
        }
        return index;
    }
    view->page               = index;
    view->ring_page          = index;
    view->ring_valid         = false;
    view->ring_target        = 0;
    view->ring_display       = 0.0f;
    view->switch_anim.active = false;
    build_page(view, data);
    apply_data(view, data);
    ring_apply_styles(view);
    ring_apply_angle(view, view->ring_anim.angle);
    return index;
}

void system_infos_view_update(system_infos_view_t *view, const system_infos_page_data_t *data)
{
    if (view == NULL || data == NULL) {
        return;
    }
    apply_data(view, data);
}

void system_infos_view_tick(system_infos_view_t *view, uint32_t now_ms)
{
    if (view == NULL) {
        return;
    }
    if (view->ring_anim.animating) {
        uint32_t elapsed = now_ms - view->ring_anim.start_tick;
        float t          = (float)elapsed / (float)SYSTEM_INFOS_RING_ANIM_MS;
        if (t > 1.0f) {
            t = 1.0f;
        }
        const float eased     = ease_out_cubic(t);
        view->ring_anim.angle = view->ring_anim.angle_from +
                                (view->ring_anim.angle_to - view->ring_anim.angle_from) * eased;
        ring_apply_angle(view, view->ring_anim.angle);
        if (t >= 1.0f) {
            view->ring_anim.angle     = view->ring_anim.angle_to;
            view->ring_anim.animating = false;
        }
    }
    if (view->switch_anim.active) {
        system_infos_switch_anim_t *anim = &view->switch_anim;
        uint32_t elapsed                 = now_ms - anim->start_tick;
        if (elapsed > SYSTEM_INFOS_SWITCH_ANIM_MS) {
            elapsed = SYSTEM_INFOS_SWITCH_ANIM_MS;
        }
        /* Fade only the hero value label: one small invalid area per frame,
         * leaving the 32-entry LVGL invalid-area buffer room for the eight
         * moving ring icons. */
        const lv_opa_t opa = (lv_opa_t)((LV_OPA_COVER * elapsed) / SYSTEM_INFOS_SWITCH_ANIM_MS);
        if (view->active.hero_value != NULL) {
            lv_obj_set_style_opa(view->active.hero_value, opa, 0);
        }
        if (elapsed >= SYSTEM_INFOS_SWITCH_ANIM_MS) {
            if (view->active.hero_value != NULL) {
                lv_obj_set_style_opa(view->active.hero_value, LV_OPA_COVER, 0);
            }
            anim->active = false;
        }
    }
    if (view == NULL || view->active.hero_arc == NULL ||
        view->hero_kind != SYSTEM_INFOS_HERO_RING) {
        return;
    }
    const float target = (float)(view->ring_valid ? view->ring_target : 0);
    if (view->ring_display < target) {
        view->ring_display += 3.0f;
        if (view->ring_display > target) {
            view->ring_display = target;
        }
    } else if (view->ring_display > target) {
        view->ring_display -= 3.0f;
        if (view->ring_display < target) {
            view->ring_display = target;
        }
    } else {
        return;
    }
    int32_t arc_value = (int32_t)lroundf(view->ring_display);
    if (arc_value > 99) {
        arc_value = 99;
    }
    lv_arc_set_value(view->active.hero_arc, arc_value);
}

bool system_infos_view_is_animating(const system_infos_view_t *view)
{
    if (view == NULL) {
        return false;
    }
    return view->ring_anim.animating || view->switch_anim.active;
}
