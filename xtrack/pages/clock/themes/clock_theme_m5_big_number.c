/**
 * @file  clock_theme_m5_big_number.c
 * @brief Big-number face: four recolored 120x140 digit images in a 2x2 grid
 *
 * C port of clock_theme_m5_big_number.cpp from esp-clock (Queqiongtao/
 * esp32-firmware-collection, esp32s3/clock).
 */
#include "clock_theme.h"

#include <stdio.h>

#include "clock_assets.h"

#define THEME_SIZE 466

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *const s_month[12]  = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                         "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static const uint32_t s_palettes[4][4] = {
    {0xDDF7FFu, 0x79E0FFu, 0xFFD1B8u, 0xFF7A59u},
    {0xD9FFF2u, 0x63E6BEu, 0xE6D9FFu, 0x9B7BFFu},
    {0xFFF0C2u, 0xFFC857u, 0xB8E6FFu, 0x5CA9E6u},
    {0xFFFFFFu, 0xD9D9D9u, 0xFFB3C7u, 0xFF5C8Au},
};
static const uint32_t s_date_colors[4] = {0x8FA6ADu, 0x9AA6B2u, 0xB8A99Au, 0xB0A6B8u};
static const uint32_t s_rule_colors[4] = {0xFF7A59u, 0x9B7BFFu, 0x5CA9E6u, 0xFF5C8Au};

static lv_obj_t *s_digits[4];
static lv_obj_t *s_date;
static lv_obj_t *s_rule;
static int s_last_hour   = -1;
static int s_last_minute = -1;

static lv_obj_t *big_create(lv_obj_t *parent)
{
    lv_obj_t *container = lv_obj_create(parent);
    lv_obj_remove_style_all(container);
    lv_obj_clear_flag(container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(container, THEME_SIZE, THEME_SIZE);
    lv_obj_set_style_bg_color(container, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(container, LV_OPA_COVER, 0);
    lv_obj_center(container);

    s_last_hour                = -1;
    s_last_minute              = -1;
    static const int32_t xs[4] = {-42, 42, -42, 42};
    static const int32_t ys[4] = {-71, -71, 31, 31};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *img = lv_image_create(container);
        lv_obj_align(img, LV_ALIGN_CENTER, xs[i], ys[i]);
        lv_obj_set_style_image_recolor(img, lv_color_hex(s_palettes[0][i]), 0);
        lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
        s_digits[i] = img;
    }

    s_rule = lv_obj_create(container);
    lv_obj_remove_style_all(s_rule);
    lv_obj_clear_flag(s_rule, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_rule, 36, 2);
    lv_obj_set_style_radius(s_rule, 1, 0);
    lv_obj_set_style_bg_color(s_rule, lv_color_hex(s_rule_colors[0]), 0);
    lv_obj_set_style_bg_opa(s_rule, LV_OPA_40, 0);
    lv_obj_align(s_rule, LV_ALIGN_CENTER, 0, 106);

    s_date = lv_label_create(container);
    lv_obj_set_style_text_font(s_date, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(s_date, lv_color_hex(s_date_colors[0]), 0);
    lv_obj_set_style_text_letter_space(s_date, 1, 0);
    lv_obj_set_style_text_opa(s_date, LV_OPA_80, 0);
    lv_label_set_text(s_date, "--- -- ---");
    lv_obj_align(s_date, LV_ALIGN_CENTER, 0, 130);
    return container;
}

static const lv_image_dsc_t *big_digit_image(int digit)
{
    switch (digit) {
    case 0:
        return &big_number_0;
    case 1:
        return &big_number_1;
    case 2:
        return &big_number_2;
    case 3:
        return &big_number_3;
    case 4:
        return &big_number_4;
    case 5:
        return &big_number_5;
    case 6:
        return &big_number_6;
    case 7:
        return &big_number_7;
    case 8:
        return &big_number_8;
    case 9:
    default:
        return &big_number_9;
    }
}

static bool big_update(const struct tm *tm)
{
    char date_text[24];
    snprintf(date_text, sizeof(date_text), "%s %02d %s", s_weekday[tm->tm_wday % 7], tm->tm_mday,
             s_month[tm->tm_mon % 12]);
    bool changed = clock_theme_set_label_text(s_date, date_text);
    if (tm->tm_hour == s_last_hour && tm->tm_min == s_last_minute) {
        return changed;
    }
    s_last_hour         = tm->tm_hour;
    s_last_minute       = tm->tm_min;
    const int digits[4] = {tm->tm_hour / 10, tm->tm_hour % 10, tm->tm_min / 10, tm->tm_min % 10};
    for (int i = 0; i < 4; ++i) {
        lv_image_set_src(s_digits[i], big_digit_image(digits[i]));
    }
    return true;
}

const clock_theme_t g_clock_theme_m5_big_number = {
    .name   = "m5_big_number",
    .create = big_create,
    .update = big_update,
};
