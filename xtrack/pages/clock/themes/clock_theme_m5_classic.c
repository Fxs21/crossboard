/**
 * @file  clock_theme_m5_classic.c
 * @brief Classic analog face: dark dial, cream hands, red seconds and a date pill
 *
 * C port of clock_theme_m5_classic.cpp from esp-clock (Queqiongtao/
 * esp32-firmware-collection, esp32s3/clock).
 */
#include "clock_theme.h"

#include <math.h>
#include <stdio.h>

#include "clock_assets.h"

#define THEME_SIZE 466
#define CENTER     233
#define PI         3.14159265358979323846f

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

static lv_obj_t *s_time;
static lv_obj_t *s_weekday_label;
static lv_obj_t *s_date;
static lv_obj_t *s_hour;
static lv_obj_t *s_minute;
static lv_obj_t *s_second;

static lv_obj_t *make_root(lv_obj_t *parent, uint32_t bg)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_remove_style_all(container);
    lv_obj_clear_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(container, THEME_SIZE, THEME_SIZE);
    lv_obj_set_style_bg_color(container, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(container, LV_OPA_COVER, 0);
    lv_obj_center(container);
    return container;
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, 0);
    lv_label_set_text(label, "--");
    return label;
}

static lv_obj_t *make_panel(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius, uint32_t color,
                            lv_opa_t opa)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(panel, w, h);
    lv_obj_set_style_radius(panel, radius, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(panel, opa, 0);
    return panel;
}

static void replace_zero_with_o(char *text)
{
    for (char *p = text; *p != '\0'; ++p) {
        if (*p == '0') {
            *p = 'O';
        }
    }
}

static lv_obj_t *make_hand(lv_obj_t *parent, const lv_image_dsc_t *src, int32_t height,
                           int32_t anchor_offset)
{
    lv_obj_t *hand = lv_image_create(parent);
    lv_image_set_src(hand, src);
    lv_obj_set_pos(hand, CENTER - anchor_offset, CENTER - height / 2);
    lv_image_set_pivot(hand, anchor_offset, height / 2);
    return hand;
}

static void set_hand_rotation(lv_obj_t *hand, double degrees)
{
    if (hand != NULL) {
        lv_image_set_rotation(hand, (int32_t)lround(degrees * 10.0));
    }
}

/* LVGL 9.5 canvas uses an ARGB8888 layer internally; the draw unit does the
 * actual rendering, so this replaces the upstream C++ lambda with a C hook. */
static void canvas_delete_cb(lv_event_t *event)
{
    lv_draw_buf_t *buf = lv_event_get_user_data(event);
    if (buf != NULL) {
        lv_draw_buf_destroy(buf);
    }
}

static void make_classic_ticks(lv_obj_t *parent)
{
    const int32_t tick_gap           = 9;
    const int32_t hour_tick_length   = 28;
    const int32_t minute_tick_length = 14;
    const int32_t outer_radius       = CENTER - tick_gap;

    lv_draw_buf_t *draw_buf =
        lv_draw_buf_create(THEME_SIZE, THEME_SIZE, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (draw_buf == NULL) {
        return;
    }
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_draw_buf(canvas, draw_buf);
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);
    lv_obj_center(canvas);
    lv_obj_add_event_cb(canvas, canvas_delete_cb, LV_EVENT_DELETE, draw_buf);

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    for (int i = 0; i < 60; ++i) {
        const bool hour_tick       = (i % 5) == 0;
        const int32_t tick_length  = hour_tick ? hour_tick_length : minute_tick_length;
        const int32_t inner_radius = outer_radius - tick_length;
        const float angle          = (-90.0f + (float)i * 6.0f) * PI / 180.0f;

        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = lv_color_hex(hour_tick ? 0x6E6E6Eu : 0x454545u);
        dsc.width = 2;
        dsc.p1.x  = CENTER + lroundf((float)inner_radius * cosf(angle));
        dsc.p1.y  = CENTER + lroundf((float)inner_radius * sinf(angle));
        dsc.p2.x  = CENTER + lroundf((float)outer_radius * cosf(angle));
        dsc.p2.y  = CENTER + lroundf((float)outer_radius * sinf(angle));
        lv_draw_line(&layer, &dsc);
    }
    lv_canvas_finish_layer(canvas, &layer);
}

static lv_obj_t *m5_classic_create(lv_obj_t *parent)
{
    s_time          = NULL;
    s_weekday_label = NULL;
    s_date          = NULL;

    lv_obj_t *container = make_root(parent, 0x000000u);
    make_classic_ticks(container);

    lv_obj_t *sub_panel =
        make_panel(container, 358, 358, LV_RADIUS_CIRCLE, 0x1B1B1Bu, LV_OPA_COVER);
    lv_obj_center(sub_panel);

    s_time = make_label(container, &lv_font_maple_mono_medium_28, 0xD9D9D9u);
    lv_obj_align(s_time, LV_ALIGN_CENTER, 0, 104);
    s_weekday_label = make_label(container, &lv_font_maple_mono_medium_24, 0xA8A8A8u);
    lv_obj_align(s_weekday_label, LV_ALIGN_CENTER, 0, 142);

    lv_obj_t *date_panel = make_panel(container, 56, 38, LV_RADIUS_CIRCLE, 0x0D0D0Du, LV_OPA_COVER);
    lv_obj_set_style_border_width(date_panel, 1, 0);
    lv_obj_set_style_border_color(date_panel, lv_color_hex(0x3A3A3Au), 0);
    lv_obj_set_style_border_opa(date_panel, LV_OPA_COVER, 0);
    lv_obj_align(date_panel, LV_ALIGN_CENTER, 125, 0);
    s_date = make_label(date_panel, &lv_font_maple_mono_medium_24, 0xB8B8B8u);
    lv_obj_center(s_date);

    s_hour   = make_hand(container, &classic_hour_hand, 14, 18);
    s_minute = make_hand(container, &classic_minute_hand, 8, 20);
    s_second = make_hand(container, &classic_second_hand, 14, 29);

    lv_obj_t *cap = make_panel(container, 16, 16, LV_RADIUS_CIRCLE, 0xE22B2Bu, LV_OPA_COVER);
    lv_obj_center(cap);
    return container;
}

static bool m5_classic_update(const struct tm *tm)
{
    char time_text[8];
    char date_text[4];
    snprintf(time_text, sizeof(time_text), "%02d:%02d", tm->tm_hour, tm->tm_min);
    snprintf(date_text, sizeof(date_text), "%02d", tm->tm_mday);
    replace_zero_with_o(time_text);
    replace_zero_with_o(date_text);

    clock_theme_set_label_text(s_time, time_text);
    clock_theme_set_label_text(s_weekday_label, s_weekday[tm->tm_wday % 7]);
    clock_theme_set_label_text(s_date, date_text);

    const double second_angle = (double)tm->tm_sec * 6.0 - 90.0;
    const double minute_angle = ((double)tm->tm_min + (double)tm->tm_sec / 60.0) * 6.0 - 90.0;
    const double hour_angle =
        (((double)(tm->tm_hour % 12) + (double)tm->tm_min / 60.0 + (double)tm->tm_sec / 3600.0) *
         30.0) -
        90.0;
    set_hand_rotation(s_hour, hour_angle);
    set_hand_rotation(s_minute, minute_angle);
    set_hand_rotation(s_second, second_angle);
    return true;
}

const clock_theme_t g_clock_theme_m5_classic = {
    .name   = "m5_classic",
    .create = m5_classic_create,
    .update = m5_classic_update,
};
