/**
 * @file  clock_theme_analog.c
 * @brief Mechanical clock face: layered bezel, raised markers, date window,
 *        small seconds sub-dial and outlined cream hands
 *
 * C port of clock_theme_analog.cpp from esp-clock (Queqiongtao/
 * esp32-firmware-collection, esp32s3/clock).
 */
#include "clock_theme.h"

#include <stdio.h>

#define COLOR_BG       lv_color_hex(0x000000)
#define COLOR_OUTER    lv_color_hex(0x2a2a2a)
#define COLOR_BEVEL    lv_color_hex(0x565656)
#define COLOR_INNER    lv_color_hex(0x1f1f1f)
#define COLOR_MINOR    lv_color_hex(0x7a7a7a)
#define COLOR_MAJOR    lv_color_hex(0xb8b8b8)
#define COLOR_MARKER   lv_color_hex(0xede9df)
#define COLOR_HAND     lv_color_hex(0xf3efe5)
#define COLOR_ACCENT   lv_color_hex(0xff453a)
#define COLOR_OUTLINE  lv_color_hex(0x000000)
#define COLOR_FRAME    lv_color_hex(0x242424)
#define COLOR_DATE_BDR lv_color_hex(0x4a4a4a)
#define COLOR_DATE_FG  lv_color_hex(0xf0e6d2)
#define COLOR_WEEKDAY  lv_color_hex(0x9a9a9a)
#define COLOR_BRAND    lv_color_hex(0x5f5f5f)

#define DIAL_SIZE            466
#define MINUTE_SCALE_SIZE    426
#define MARKER_SCALE_SIZE    396
#define SUB_DIAL_FRAME_SIZE  112
#define SUB_DIAL_WINDOW_SIZE 104
#define SUB_DIAL_SCALE_SIZE  100
#define HOUR_HAND_LENGTH     112
#define MINUTE_HAND_LENGTH   150
#define SUB_SECOND_LENGTH    36
#define SUB_SECOND_TAIL_LEN  10
#define SUB_DIAL_OFFSET_Y    115
#define DATE_WINDOW_OFFSET_X 126

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

static lv_obj_t *s_scale;
static lv_obj_t *s_sub_scale;
static lv_obj_t *s_date_day;
static lv_obj_t *s_date_weekday;
static lv_obj_t *s_hour_back;
static lv_obj_t *s_hour_fg;
static lv_obj_t *s_minute_back;
static lv_obj_t *s_minute_fg;
static lv_obj_t *s_sub_second_tail;
static lv_obj_t *s_sub_second_back;
static lv_obj_t *s_sub_second_fg;

static lv_obj_t *ring_create(lv_obj_t *parent, int32_t size, int32_t width, lv_color_t color)
{
    lv_obj_t *ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(ring, size, size);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(ring, color, 0);
    lv_obj_set_style_border_width(ring, width, 0);
    lv_obj_center(ring);
    return ring;
}

static lv_obj_t *box_create(lv_obj_t *parent, int32_t width, int32_t height, lv_color_t color,
                            lv_opa_t opa, int32_t radius)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(box, width, height);
    lv_obj_set_style_radius(box, radius, 0);
    lv_obj_set_style_bg_color(box, color, 0);
    lv_obj_set_style_bg_opa(box, opa, 0);
    return box;
}

static lv_obj_t *dot_create(lv_obj_t *parent, int32_t size, lv_color_t color)
{
    lv_obj_t *dot = box_create(parent, size, size, color, LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_center(dot);
    return dot;
}

static lv_obj_t *hand_create(lv_obj_t *parent, lv_color_t color, int32_t width)
{
    lv_obj_t *hand = lv_line_create(parent);
    lv_obj_set_style_line_color(hand, color, 0);
    lv_obj_set_style_line_width(hand, width, 0);
    lv_obj_set_style_line_rounded(hand, true, 0);
    return hand;
}

static lv_obj_t *scale_common_create(lv_obj_t *parent, int32_t size, uint32_t ticks,
                                     uint32_t major_every)
{
    lv_obj_t *scale = lv_scale_create(parent);
    lv_obj_remove_style_all(scale);
    lv_obj_clear_flag(scale, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(scale, size, size);
    lv_obj_center(scale);
    lv_scale_set_mode(scale, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_label_show(scale, false);
    lv_scale_set_total_tick_count(scale, ticks);
    lv_scale_set_major_tick_every(scale, major_every);
    lv_scale_set_range(scale, 0, 3600);
    lv_scale_set_angle_range(scale, 360);
    lv_scale_set_rotation(scale, 270);
    return scale;
}

static lv_obj_t *minute_scale_create(lv_obj_t *parent)
{
    lv_obj_t *scale = scale_common_create(parent, MINUTE_SCALE_SIZE, 61, 5);
    lv_obj_set_style_line_color(scale, COLOR_MINOR, LV_PART_ITEMS);
    lv_obj_set_style_line_width(scale, 1, LV_PART_ITEMS);
    lv_obj_set_style_length(scale, 7, LV_PART_ITEMS);
    lv_obj_set_style_line_color(scale, COLOR_MAJOR, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_length(scale, 11, LV_PART_INDICATOR);
    return scale;
}

static lv_obj_t *marker_scale_create(lv_obj_t *parent)
{
    lv_obj_t *scale = scale_common_create(parent, MARKER_SCALE_SIZE, 13, 1);
    lv_scale_set_range(scale, 0, 12);
    lv_obj_set_style_line_color(scale, COLOR_MARKER, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 7, LV_PART_INDICATOR);
    lv_obj_set_style_length(scale, 15, LV_PART_INDICATOR);
    lv_obj_set_style_line_rounded(scale, true, LV_PART_INDICATOR);
    return scale;
}

static void date_window_create(lv_obj_t *parent)
{
    lv_obj_t *frame = box_create(parent, 82, 62, COLOR_FRAME, LV_OPA_COVER, 7);
    lv_obj_align(frame, LV_ALIGN_CENTER, DATE_WINDOW_OFFSET_X, 0);

    lv_obj_t *window = box_create(frame, 74, 54, COLOR_BG, LV_OPA_COVER, 4);
    lv_obj_set_style_border_width(window, 1, 0);
    lv_obj_set_style_border_color(window, COLOR_DATE_BDR, 0);
    lv_obj_set_style_border_opa(window, LV_OPA_COVER, 0);
    lv_obj_center(window);

    s_date_weekday = lv_label_create(window);
    lv_obj_set_style_text_font(s_date_weekday, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(s_date_weekday, COLOR_WEEKDAY, 0);
    lv_obj_set_style_text_letter_space(s_date_weekday, 1, 0);
    lv_label_set_text(s_date_weekday, "---");
    lv_obj_align(s_date_weekday, LV_ALIGN_TOP_MID, 0, 6);

    s_date_day = lv_label_create(window);
    lv_obj_set_style_text_font(s_date_day, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(s_date_day, COLOR_DATE_FG, 0);
    lv_label_set_text(s_date_day, "--");
    lv_obj_align(s_date_day, LV_ALIGN_TOP_MID, 0, 21);
}

static void sub_dial_create(lv_obj_t *parent)
{
    lv_obj_t *frame = box_create(parent, SUB_DIAL_FRAME_SIZE, SUB_DIAL_FRAME_SIZE, COLOR_FRAME,
                                 LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_align(frame, LV_ALIGN_CENTER, 0, SUB_DIAL_OFFSET_Y);

    lv_obj_t *window = box_create(frame, SUB_DIAL_WINDOW_SIZE, SUB_DIAL_WINDOW_SIZE, COLOR_BG,
                                  LV_OPA_COVER, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(window, 1, 0);
    lv_obj_set_style_border_color(window, COLOR_DATE_BDR, 0);
    lv_obj_set_style_border_opa(window, LV_OPA_COVER, 0);
    lv_obj_center(window);

    lv_obj_t *scale = scale_common_create(window, SUB_DIAL_SCALE_SIZE, 61, 5);
    lv_obj_set_style_line_color(scale, COLOR_MINOR, LV_PART_ITEMS);
    lv_obj_set_style_line_width(scale, 1, LV_PART_ITEMS);
    lv_obj_set_style_length(scale, 4, LV_PART_ITEMS);
    lv_obj_set_style_line_color(scale, COLOR_MAJOR, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_length(scale, 7, LV_PART_INDICATOR);
    s_sub_scale = scale;

    s_sub_second_tail = hand_create(scale, COLOR_ACCENT, 2);
    s_sub_second_back = hand_create(scale, COLOR_OUTLINE, 4);
    s_sub_second_fg   = hand_create(scale, COLOR_ACCENT, 2);
    dot_create(scale, 10, COLOR_HAND);
    dot_create(scale, 4, COLOR_ACCENT);
}

static lv_obj_t *analog_create(lv_obj_t *parent)
{
    s_scale        = NULL;
    s_sub_scale    = NULL;
    s_date_day     = NULL;
    s_date_weekday = NULL;

    lv_obj_t *dial = lv_obj_create(parent);
    lv_obj_remove_style_all(dial);
    lv_obj_clear_flag(dial, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(dial, DIAL_SIZE, DIAL_SIZE);
    lv_obj_set_style_bg_color(dial, COLOR_BG, 0);
    lv_obj_set_style_bg_opa(dial, LV_OPA_COVER, 0);
    lv_obj_center(dial);

    /* Layered bezel: outer hairline, bright bevel, inner hairline. */
    ring_create(dial, DIAL_SIZE - 8, 1, COLOR_OUTER);
    ring_create(dial, DIAL_SIZE - 20, 2, COLOR_BEVEL);
    ring_create(dial, DIAL_SIZE - 34, 1, COLOR_INNER);

    s_scale = minute_scale_create(dial);
    marker_scale_create(dial);

    lv_obj_t *brand = lv_label_create(dial);
    lv_obj_set_style_text_font(brand, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(brand, COLOR_BRAND, 0);
    lv_obj_set_style_text_letter_space(brand, 3, 0);
    lv_label_set_text(brand, "MECHANICAL");
    lv_obj_align(brand, LV_ALIGN_TOP_MID, 0, 154);

    date_window_create(dial);
    sub_dial_create(dial);

    /* Hand layer created last so it renders above markers, date and sub-dial. */
    lv_obj_t *hand_layer = lv_obj_create(dial);
    lv_obj_remove_style_all(hand_layer);
    lv_obj_clear_flag(hand_layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(hand_layer, MINUTE_SCALE_SIZE, MINUTE_SCALE_SIZE);
    lv_obj_set_style_bg_opa(hand_layer, LV_OPA_TRANSP, 0);
    lv_obj_center(hand_layer);

    s_hour_back   = hand_create(hand_layer, COLOR_OUTLINE, 17);
    s_hour_fg     = hand_create(hand_layer, COLOR_HAND, 11);
    s_minute_back = hand_create(hand_layer, COLOR_OUTLINE, 14);
    s_minute_fg   = hand_create(hand_layer, COLOR_HAND, 8);
    dot_create(hand_layer, 30, COLOR_FRAME);
    dot_create(hand_layer, 20, COLOR_HAND);
    dot_create(hand_layer, 8, COLOR_ACCENT);
    return dial;
}

static bool analog_update(const struct tm *tm)
{
    if (s_scale == NULL || s_sub_scale == NULL) {
        return false;
    }
    const int32_t hour_value   = (tm->tm_hour % 12) * 300 + tm->tm_min * 5 + tm->tm_sec / 12;
    const int32_t minute_value = tm->tm_min * 60 + tm->tm_sec;
    const int32_t second_value = tm->tm_sec * 60;
    const int32_t tail_value   = (second_value + 1800) % 3600;

    lv_scale_set_line_needle_value(s_scale, s_hour_back, HOUR_HAND_LENGTH, hour_value);
    lv_scale_set_line_needle_value(s_scale, s_hour_fg, HOUR_HAND_LENGTH, hour_value);
    lv_scale_set_line_needle_value(s_scale, s_minute_back, MINUTE_HAND_LENGTH, minute_value);
    lv_scale_set_line_needle_value(s_scale, s_minute_fg, MINUTE_HAND_LENGTH, minute_value);
    lv_scale_set_line_needle_value(s_sub_scale, s_sub_second_tail, SUB_SECOND_TAIL_LEN, tail_value);
    lv_scale_set_line_needle_value(s_sub_scale, s_sub_second_back, SUB_SECOND_LENGTH, second_value);
    lv_scale_set_line_needle_value(s_sub_scale, s_sub_second_fg, SUB_SECOND_LENGTH, second_value);

    char weekday_text[8];
    char day_text[4];
    snprintf(weekday_text, sizeof(weekday_text), "%s", s_weekday[tm->tm_wday % 7]);
    snprintf(day_text, sizeof(day_text), "%02d", tm->tm_mday);
    clock_theme_set_label_text(s_date_weekday, weekday_text);
    clock_theme_set_label_text(s_date_day, day_text);
    return true;
}

const clock_theme_t g_clock_theme_analog = {
    .name   = "analog",
    .create = analog_create,
    .update = analog_update,
};
