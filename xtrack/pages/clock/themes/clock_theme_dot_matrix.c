/**
 * @file  clock_theme_dot_matrix.c
 * @brief Dot-matrix face: 15x25 dot digits with a cyan-to-violet gradient
 *
 * C port of clock_theme_dot_matrix.cpp and dot_matrix_glyphs.h from esp-clock
 * (Queqiongtao/esp32-firmware-collection, esp32s3/clock).
 *
 * Glyph source: Ubuntu Sans variable, Ubuntu font package (Ubuntu Font
 * Licence 1.0). Copyright 2011, 2022, 2023 Canonical Ltd. 15x25 digit subset,
 * wdth=75 wght=750; bit 14 is the leftmost dot.
 */
#include "clock_theme.h"

#include <stdio.h>

#define THEME_SIZE     466
#define DOT_SIZE       4
#define PITCH          6
#define GLYPH_WIDTH    15
#define GLYPH_HEIGHT   25
#define PANEL_WIDTH    (64 * PITCH + DOT_SIZE)
#define PANEL_HEIGHT   ((GLYPH_HEIGHT - 1) * PITCH + DOT_SIZE)
#define PANEL_LEFT     ((THEME_SIZE - PANEL_WIDTH) / 2)
#define PANEL_TOP      158
#define SECONDS_WIDTH  64
#define SECONDS_HEIGHT 40
#define SECONDS_TOP    330

#define COLOR_BACKGROUND 0x000000u
#define COLOR_CYAN       0x7CE9F7u
#define COLOR_BLUE       0x91B5FFu
#define COLOR_PURPLE     0xC5A1FFu
#define COLOR_COLON_DIM  0x394766u
#define COLOR_DATE       0xA6ABB5u
#define COLOR_SECONDS    0xB4A0D9u

static const int32_t s_digit_columns[4] = {0, 16, 34, 50};
static const int32_t s_colon_column     = 32;
static const int32_t s_colon_rows[2]    = {8, 16};

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *const s_month[12]  = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                         "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static const uint16_t s_glyphs[10][GLYPH_HEIGHT] = {
    {0x03E0, 0x07F0, 0x0FF8, 0x1FFC, 0x1F7C, 0x1E3C, 0x3E3C, 0x3E3E, 0x3E3E,
     0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E,
     0x1E3C, 0x1E3C, 0x1F7C, 0x1FFC, 0x0FF8, 0x07F0, 0x03E0},
    {0x0060, 0x00F0, 0x01F0, 0x03F0, 0x0FF0, 0x1FF0, 0x1FF0, 0x0FF0, 0x01F0,
     0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0,
     0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x01F0, 0x00E0},
    {0x07E0, 0x1FF8, 0x3FF8, 0x1FFC, 0x087C, 0x007C, 0x003C, 0x007C, 0x007C,
     0x007C, 0x00F8, 0x01F0, 0x01F0, 0x03E0, 0x07C0, 0x07C0, 0x0F80, 0x0F80,
     0x1F00, 0x1F00, 0x1F00, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFC},
    {0x0FE0, 0x1FF0, 0x1FF8, 0x1FFC, 0x08FC, 0x007C, 0x007C, 0x007C, 0x007C,
     0x00F8, 0x07F8, 0x07F0, 0x07F0, 0x07F8, 0x007C, 0x007C, 0x003E, 0x003E,
     0x003E, 0x007C, 0x10FC, 0x1FFC, 0x3FF8, 0x3FF0, 0x0FC0},
    {0x0078, 0x00F8, 0x00F8, 0x01F8, 0x01F8, 0x03F8, 0x03F8, 0x07F8, 0x0778,
     0x0F78, 0x0F78, 0x0E78, 0x1E78, 0x1C78, 0x3C78, 0x3C78, 0x3FFF, 0x3FFF,
     0x3FFF, 0x007C, 0x0078, 0x0078, 0x0078, 0x0078, 0x0038},
    {0x07F8, 0x0FFC, 0x0FFC, 0x0FFC, 0x0F00, 0x0F00, 0x0F00, 0x0F00, 0x0F00,
     0x0F00, 0x0FE0, 0x1FF0, 0x0FF8, 0x01FC, 0x007C, 0x007C, 0x003E, 0x003E,
     0x003C, 0x007C, 0x10FC, 0x1FF8, 0x1FF8, 0x3FF0, 0x0FC0},
    {0x0018, 0x00FC, 0x01FC, 0x03FC, 0x07E0, 0x0FC0, 0x0F80, 0x1F00, 0x1F00,
     0x1FC0, 0x1FF8, 0x3FF8, 0x3FFC, 0x3E7C, 0x3E3E, 0x3E3E, 0x3E3E, 0x3E3E,
     0x3E3E, 0x1E3E, 0x1F3C, 0x1FFC, 0x0FF8, 0x07F0, 0x03E0},
    {0x1FFC, 0x3FFE, 0x3FFE, 0x3FFE, 0x007C, 0x007C, 0x0078, 0x0078, 0x00F8,
     0x00F0, 0x01F0, 0x01F0, 0x01E0, 0x03E0, 0x03E0, 0x03C0, 0x03C0, 0x07C0,
     0x07C0, 0x07C0, 0x0780, 0x0780, 0x0F80, 0x0F80, 0x0000},
    {0x03E0, 0x0FF0, 0x0FF8, 0x1FFC, 0x1E3C, 0x3E3C, 0x3E3C, 0x1E3C, 0x1F3C,
     0x1FF8, 0x0FF8, 0x07F0, 0x07F0, 0x0FF8, 0x1FFC, 0x1E7C, 0x3E3E, 0x3E3E,
     0x3E3E, 0x3E3E, 0x3E3E, 0x1FFC, 0x1FFC, 0x0FF8, 0x03E0},
    {0x03E0, 0x0FF0, 0x0FF8, 0x1FFC, 0x1E7C, 0x3E3C, 0x3E3E, 0x3E3E, 0x3E3E,
     0x3E3E, 0x3E3E, 0x3F3E, 0x1FFE, 0x1FFE, 0x0FFC, 0x017C, 0x007C, 0x007C,
     0x00F8, 0x01F8, 0x03F0, 0x1FE0, 0x1FC0, 0x1F80, 0x0800},
};

/* Small seconds use separate 5x7 glyphs, 4 px lamps on a 6 px pitch. */
static const uint8_t s_small_digits[10][7] = {
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E},
    {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E},
};

typedef struct {
    lv_obj_t *root;
    lv_obj_t *time_canvas;
    lv_obj_t *seconds_canvas;
    lv_obj_t *colon[2];
    lv_obj_t *date_label;
    int hour;
    int minute;
    int second;
    int mday;
    int month;
    int wday;
} dot_state_t;

static dot_state_t s_state;

static void canvas_delete_cb(lv_event_t *event)
{
    lv_draw_buf_t *buffer = lv_event_get_user_data(event);
    if (buffer != NULL) {
        lv_draw_buf_destroy(buffer);
    }
}

static void draw_lamp(lv_layer_t *layer, int32_t x, int32_t y, int32_t size, uint32_t color)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color         = lv_color_hex(color);
    dsc.bg_opa           = LV_OPA_COVER;
    dsc.radius           = LV_RADIUS_CIRCLE;
    const lv_area_t area = {x, y, x + size - 1, y + size - 1};
    lv_draw_rect(layer, &dsc, &area);
}

static uint32_t gradient_color(int32_t x)
{
    /* The gradient belongs to the canvas, so changing digits cannot move it. */
    const int32_t half   = (PANEL_WIDTH - DOT_SIZE) / 2;
    const uint32_t from  = x <= half ? COLOR_CYAN : COLOR_BLUE;
    const uint32_t to    = x <= half ? COLOR_BLUE : COLOR_PURPLE;
    const int32_t offset = x <= half ? x : x - half;
    uint32_t color       = 0;
    for (int32_t shift = 16; shift >= 0; shift -= 8) {
        const int32_t a = (from >> shift) & 0xFF;
        const int32_t b = (to >> shift) & 0xFF;
        color |= (uint32_t)(a + (b - a) * offset / half) << shift;
    }
    return color;
}

static void render_big_digits(lv_obj_t *canvas, const uint8_t *digits)
{
    lv_canvas_fill_bg(canvas, lv_color_hex(COLOR_BACKGROUND), LV_OPA_COVER);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    for (int32_t digit = 0; digit < 4; ++digit) {
        for (int32_t row = 0; row < GLYPH_HEIGHT; ++row) {
            const uint16_t bits = s_glyphs[digits[digit]][row];
            for (int32_t col = 0; col < GLYPH_WIDTH; ++col) {
                if (bits & (1u << (GLYPH_WIDTH - col - 1))) {
                    const int32_t x = (s_digit_columns[digit] + col) * PITCH;
                    draw_lamp(&layer, x, row * PITCH, DOT_SIZE, gradient_color(x));
                }
            }
        }
    }
    lv_canvas_finish_layer(canvas, &layer);
}

static void render_small_digits(lv_obj_t *canvas, const uint8_t *digits)
{
    static const int32_t columns[2] = {0, 6};
    lv_canvas_fill_bg(canvas, lv_color_hex(COLOR_BACKGROUND), LV_OPA_COVER);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    for (int32_t digit = 0; digit < 2; ++digit) {
        for (int32_t row = 0; row < 7; ++row) {
            const uint8_t bits = s_small_digits[digits[digit]][row];
            for (int32_t col = 0; col < 5; ++col) {
                if (bits & (1u << (5 - col - 1))) {
                    draw_lamp(&layer, (columns[digit] + col) * PITCH, row * PITCH, DOT_SIZE,
                              COLOR_SECONDS);
                }
            }
        }
    }
    lv_canvas_finish_layer(canvas, &layer);
}

static lv_obj_t *make_canvas(lv_obj_t *parent, int32_t width, int32_t height)
{
    lv_draw_buf_t *buffer =
        lv_draw_buf_create(width, height, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (buffer == NULL) {
        return NULL;
    }
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_draw_buf(canvas, buffer);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_canvas_fill_bg(canvas, lv_color_hex(COLOR_BACKGROUND), LV_OPA_COVER);
    lv_obj_add_event_cb(canvas, canvas_delete_cb, LV_EVENT_DELETE, buffer);
    return canvas;
}

static lv_obj_t *dot_matrix_create(lv_obj_t *parent)
{
    dot_state_t *s = &s_state;
    memset(s, 0, sizeof(*s));
    s->root = lv_obj_create(parent);
    lv_obj_remove_style_all(s->root);
    lv_obj_clear_flag(s->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s->root, THEME_SIZE, THEME_SIZE);
    lv_obj_center(s->root);
    lv_obj_set_style_bg_color(s->root, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(s->root, LV_OPA_COVER, 0);

    s->date_label = lv_label_create(s->root);
    lv_label_set_text(s->date_label, "--- -- ---");
    lv_obj_set_style_text_font(s->date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s->date_label, lv_color_hex(COLOR_DATE), 0);
    lv_obj_set_style_text_letter_space(s->date_label, 1, 0);
    lv_obj_align(s->date_label, LV_ALIGN_TOP_MID, 0, 111);

    s->time_canvas    = make_canvas(s->root, PANEL_WIDTH, PANEL_HEIGHT);
    s->seconds_canvas = make_canvas(s->root, SECONDS_WIDTH, SECONDS_HEIGHT);
    if (s->time_canvas == NULL || s->seconds_canvas == NULL) {
        if (s->time_canvas != NULL) {
            lv_obj_delete(s->time_canvas);
        }
        if (s->seconds_canvas != NULL) {
            lv_obj_delete(s->seconds_canvas);
        }
        s->time_canvas    = NULL;
        s->seconds_canvas = NULL;
        /* Temporary label fallback while the big draw buffers cannot be allocated. */
        lv_obj_t *time = lv_label_create(s->root);
        lv_obj_set_style_text_font(time, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(time, lv_color_hex(COLOR_BLUE), 0);
        lv_label_set_text(time, "--:--");
        lv_obj_align(time, LV_ALIGN_TOP_MID, 0, 204);
        lv_obj_t *sec = lv_label_create(s->root);
        lv_obj_set_style_text_font(sec, &lv_font_montserrat_28, 0);
        lv_obj_set_style_text_color(sec, lv_color_hex(COLOR_SECONDS), 0);
        lv_label_set_text(sec, "--");
        lv_obj_align(sec, LV_ALIGN_TOP_MID, 0, SECONDS_TOP);
        return s->root;
    }

    lv_obj_set_pos(s->time_canvas, PANEL_LEFT, PANEL_TOP);
    lv_obj_align(s->seconds_canvas, LV_ALIGN_TOP_MID, 0, SECONDS_TOP);
    for (int32_t i = 0; i < 2; ++i) {
        s->colon[i] = lv_obj_create(s->root);
        lv_obj_remove_style_all(s->colon[i]);
        lv_obj_set_size(s->colon[i], DOT_SIZE, DOT_SIZE);
        lv_obj_set_pos(s->colon[i], PANEL_LEFT + s_colon_column * PITCH,
                       PANEL_TOP + s_colon_rows[i] * PITCH);
        lv_obj_set_style_radius(s->colon[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(s->colon[i], lv_color_hex(COLOR_COLON_DIM), 0);
        lv_obj_set_style_bg_opa(s->colon[i], LV_OPA_COVER, 0);
        lv_obj_clear_flag(s->colon[i], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
    s->hour = s->minute = s->second = s->mday = s->month = s->wday = -1;
    return s->root;
}

static bool dot_matrix_update(const struct tm *tm)
{
    dot_state_t *s = &s_state;
    if (tm == NULL || s->root == NULL) {
        return false;
    }
    const bool minute_changed = s->hour != tm->tm_hour || s->minute != tm->tm_min;
    const bool date_changed =
        s->mday != tm->tm_mday || s->month != tm->tm_mon || s->wday != tm->tm_wday;
    const bool second_changed = s->second != tm->tm_sec;

    if (minute_changed && s->time_canvas != NULL) {
        const uint8_t digits[] = {(uint8_t)(tm->tm_hour / 10), (uint8_t)(tm->tm_hour % 10),
                                  (uint8_t)(tm->tm_min / 10), (uint8_t)(tm->tm_min % 10)};
        render_big_digits(s->time_canvas, digits);
    }
    if (date_changed) {
        char text[24];
        snprintf(text, sizeof(text), "%s %02d %s", s_weekday[tm->tm_wday % 7], tm->tm_mday,
                 s_month[tm->tm_mon % 12]);
        clock_theme_set_label_text(s->date_label, text);
    }
    if (second_changed && s->seconds_canvas != NULL) {
        const uint8_t digits[] = {(uint8_t)(tm->tm_sec / 10), (uint8_t)(tm->tm_sec % 10)};
        render_small_digits(s->seconds_canvas, digits);
        for (int i = 0; i < 2; ++i) {
            lv_obj_set_style_bg_color(
                s->colon[i], lv_color_hex(tm->tm_sec % 2 == 0 ? COLOR_BLUE : COLOR_COLON_DIM), 0);
        }
    }
    s->hour   = tm->tm_hour;
    s->minute = tm->tm_min;
    s->second = tm->tm_sec;
    s->mday   = tm->tm_mday;
    s->month  = tm->tm_mon;
    s->wday   = tm->tm_wday;
    return minute_changed || date_changed || second_changed;
}

const clock_theme_t g_clock_theme_dot_matrix = {
    .name   = "dot_matrix",
    .create = dot_matrix_create,
    .update = dot_matrix_update,
};
