/**
 * @file  clock_theme_m5_number_flow.c
 * @brief Number-flow face: H/M/S panels whose digits roll on each change
 *
 * C port of clock_theme_m5_number_flow.cpp from esp-clock (Queqiongtao/
 * esp32-firmware-collection, esp32s3/clock).
 */
#include "clock_theme.h"

#include <math.h>
#include <stdio.h>

#include "clock_assets.h"

#define THEME_SIZE        466
#define FLOW_PANEL_WIDTH  120
#define FLOW_PANEL_HEIGHT 152
#define FLOW_PANEL_RADIUS 51
#define FLOW_PANEL_X      135
#define FLOW_PANEL_Y      (-22)
#define FLOW_LABEL_Y      (-116)
#define FLOW_DATE_Y       82
#define FLOW_ANIMATION_MS 550u
#define FLOW_PANEL_COLOR  0x222222u
#define FLOW_MUTED_COLOR  0x8FA6ADu
#define FLOW_SECOND_COLOR 0xFF7A59u

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

typedef struct {
    uint32_t background_color;
    uint32_t panel_color;
    uint32_t time_color;
    uint32_t accent_color;
    uint32_t date_color;
} m5_flow_palette_t;

static const m5_flow_palette_t s_palettes[10] = {
    {0x000000u, FLOW_PANEL_COLOR, 0xFFFFFFu, FLOW_SECOND_COLOR, FLOW_MUTED_COLOR},
    {0xEEEEEEu, 0xE4E3E3u, 0x484848u, 0x484848u, 0x525252u},
    {0xC2EFEBu, 0xB1E1DDu, 0x566E6Cu, 0x566E6Cu, 0x6A938Fu},
    {0xEEE0CBu, 0xD9CAB2u, 0x6A5E4Du, 0x6A5E4Du, 0x948063u},
    {0xB1CC74u, 0xA4BD6Bu, 0x4B5E20u, 0x4B5E20u, 0x668323u},
    {0x8A89C0u, 0x8180B4u, 0xDFDEFFu, 0xDFDEFFu, 0xCBCBFFu},
    {0xF26419u, 0xF6722Cu, 0xFFEFE6u, 0xFFEFE6u, 0xFFD3BCu},
    {0xF2D7EEu, 0xE9C9E5u, 0x83627Eu, 0x83627Eu, 0xA4789Du},
    {0x048A81u, 0x05968Cu, 0xB1FFFAu, 0xB1FFFAu, 0x70CFC9u},
    {0x9DB4C0u, 0x92A8B3u, 0xECF8FFu, 0xECF8FFu, 0xDCF3FFu},
};

typedef struct {
    lv_obj_t *clip;
    lv_obj_t *current;
    lv_obj_t *next;
    int value;
    int previous_value;
    uint32_t start_tick;
    bool animating;
} flow_digit_t;

static lv_obj_t *s_date;
static lv_obj_t *s_root;
static lv_obj_t *s_panels[3];
static lv_obj_t *s_labels[3];
static flow_digit_t s_digits[3][2];
static int32_t s_roll_distance;

static float clampf(float value, float min_value, float max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

static float ease_out_cubic(float t)
{
    t               = clampf(t, 0.0f, 1.0f);
    const float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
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

static lv_obj_t *make_panel(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius, uint32_t color)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(panel, w, h);
    lv_obj_set_style_radius(panel, radius, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    return panel;
}

static lv_obj_t *make_flow_digit_label(lv_obj_t *parent, uint32_t color)
{
    lv_obj_t *label = make_label(parent, &CommissionerMedium80, color);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, "0");
    lv_obj_center(label);
    return label;
}

static void make_flow_digit(lv_obj_t *panel, flow_digit_t *flow, int32_t x, int32_t width,
                            int32_t height, uint32_t color)
{
    lv_obj_t *clip = lv_obj_create(panel);
    lv_obj_remove_style_all(clip);
    lv_obj_clear_flag(clip, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(clip, width, height);
    lv_obj_align(clip, LV_ALIGN_CENTER, x, 0);
    flow->clip    = clip;
    flow->current = make_flow_digit_label(clip, color);
    flow->next    = make_flow_digit_label(clip, color);
    lv_obj_add_flag(flow->next, LV_OBJ_FLAG_HIDDEN);
}

static void snap_flow_digit(flow_digit_t *flow)
{
    if (!flow->animating) {
        return;
    }
    lv_label_set_text(flow->current, lv_label_get_text(flow->next));
    lv_obj_center(flow->current);
    lv_obj_add_flag(flow->next, LV_OBJ_FLAG_HIDDEN);
    flow->animating = false;
}

static void set_flow_label_value(lv_obj_t *label, int value)
{
    char text[12];
    snprintf(text, sizeof(text), "%d", value);
    lv_label_set_text(label, text);
}

static bool set_flow_value(flow_digit_t *flow, int value)
{
    if (flow->value < 0) {
        flow->value          = value;
        flow->previous_value = value;
        set_flow_label_value(flow->current, value);
        lv_obj_center(flow->current);
        lv_obj_add_flag(flow->next, LV_OBJ_FLAG_HIDDEN);
        return true;
    }
    if (flow->value == value) {
        return false;
    }
    snap_flow_digit(flow);
    flow->previous_value = flow->value;
    flow->value          = value;
    flow->start_tick     = lv_tick_get();
    flow->animating      = true;

    set_flow_label_value(flow->current, flow->previous_value);
    lv_obj_align(flow->current, LV_ALIGN_CENTER, 0, 0);
    set_flow_label_value(flow->next, flow->value);
    lv_obj_align(flow->next, LV_ALIGN_CENTER, 0, s_roll_distance);
    lv_obj_clear_flag(flow->next, LV_OBJ_FLAG_HIDDEN);
    return true;
}

static bool tick_flow_digit(flow_digit_t *flow, uint32_t now_ms)
{
    if (!flow->animating) {
        return false;
    }
    const float progress =
        clampf((float)(now_ms - flow->start_tick) / (float)FLOW_ANIMATION_MS, 0.0f, 1.0f);
    const float eased       = ease_out_cubic(progress);
    const int32_t current_y = lroundf(-(float)s_roll_distance * eased);
    const int32_t next_y    = lroundf((float)s_roll_distance * (1.0f - eased));
    lv_obj_align(flow->current, LV_ALIGN_CENTER, 0, current_y);
    lv_obj_align(flow->next, LV_ALIGN_CENTER, 0, next_y);
    if (progress >= 1.0f) {
        lv_label_set_text(flow->current, lv_label_get_text(flow->next));
        lv_obj_center(flow->current);
        lv_obj_add_flag(flow->next, LV_OBJ_FLAG_HIDDEN);
        flow->animating = false;
    }
    return true;
}

static bool update_flow_panel(int panel_index, int value)
{
    const int tens = value / 10;
    const int ones = value % 10;
    bool changed   = set_flow_value(&s_digits[panel_index][0], tens);
    changed        = set_flow_value(&s_digits[panel_index][1], ones) || changed;
    return changed;
}

static lv_obj_t *m5_number_flow_create(lv_obj_t *parent)
{
    const m5_flow_palette_t *palette = &s_palettes[0];
    lv_obj_t *container = make_panel(parent, THEME_SIZE, THEME_SIZE, 0, palette->background_color);
    lv_obj_center(container);
    s_root = container;
    s_date = NULL;
    memset(s_panels, 0, sizeof(s_panels));
    memset(s_labels, 0, sizeof(s_labels));
    memset(s_digits, 0, sizeof(s_digits));
    for (int i = 0; i < 3; ++i) {
        for (int d = 0; d < 2; ++d) {
            s_digits[i][d].value          = -1;
            s_digits[i][d].previous_value = -1;
        }
    }

    s_roll_distance           = lv_font_get_line_height(&CommissionerMedium80);
    const int32_t digit_width = lv_font_get_glyph_width(&CommissionerMedium80, '0', '0');
    const int32_t clip_width  = digit_width + 4;
    const int32_t left_x      = -(digit_width / 2);
    const int32_t right_x     = digit_width + left_x;
    for (int i = 0; i < 3; ++i) {
        const int32_t panel_x = -FLOW_PANEL_X + i * FLOW_PANEL_X;
        s_panels[i] = make_panel(container, FLOW_PANEL_WIDTH, FLOW_PANEL_HEIGHT, FLOW_PANEL_RADIUS,
                                 palette->panel_color);
        lv_obj_align(s_panels[i], LV_ALIGN_CENTER, panel_x, FLOW_PANEL_Y);
        const uint32_t digit_color = i == 2 ? palette->accent_color : palette->time_color;
        make_flow_digit(s_panels[i], &s_digits[i][0], left_x, clip_width, s_roll_distance,
                        digit_color);
        make_flow_digit(s_panels[i], &s_digits[i][1], right_x, clip_width, s_roll_distance,
                        digit_color);
    }

    static const char *const labels[3] = {"H", "M", "S"};
    for (int i = 0; i < 3; ++i) {
        const uint32_t color = i == 2 ? palette->accent_color : palette->date_color;
        s_labels[i]          = make_label(container, &lv_font_montserrat_16, color);
        lv_obj_set_style_text_opa(s_labels[i], LV_OPA_COVER, 0);
        lv_label_set_text(s_labels[i], labels[i]);
        lv_obj_align(s_labels[i], LV_ALIGN_CENTER, -FLOW_PANEL_X + i * FLOW_PANEL_X, FLOW_LABEL_Y);
    }
    s_date = make_label(container, &lv_font_montserrat_28, palette->date_color);
    lv_obj_align(s_date, LV_ALIGN_CENTER, 0, FLOW_DATE_Y);
    return container;
}

static bool m5_number_flow_update(const struct tm *tm)
{
    char text[32];
    bool changed = update_flow_panel(0, tm->tm_hour);
    changed      = update_flow_panel(1, tm->tm_min) || changed;
    changed      = update_flow_panel(2, tm->tm_sec) || changed;
    snprintf(text, sizeof(text), "%d/%d/%d %s", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             s_weekday[tm->tm_wday % 7]);
    const bool date_changed = clock_theme_set_label_text(s_date, text);
    return changed || date_changed;
}

static bool m5_number_flow_tick(uint32_t now_ms)
{
    bool changed = false;
    for (int i = 0; i < 3; ++i) {
        for (int d = 0; d < 2; ++d) {
            changed = tick_flow_digit(&s_digits[i][d], now_ms) || changed;
        }
    }
    return changed;
}

const clock_theme_t g_clock_theme_m5_number_flow = {
    .name   = "m5_number_flow",
    .create = m5_number_flow_create,
    .update = m5_number_flow_update,
    .tick   = m5_number_flow_tick,
};
