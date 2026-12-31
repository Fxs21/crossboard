/**
 * @file  clock_theme_m5_simple.c
 * @brief Simple M5-style face: mint date pill, dot ticks and an animated second dot
 *
 * C port of clock_theme_m5_simple.cpp from esp-clock (Queqiongtao/
 * esp32-firmware-collection, esp32s3/clock).
 */
#include "clock_theme.h"

#include <math.h>
#include <stdio.h>

#include "clock_assets.h"

#define THEME_SIZE               466
#define CENTER                   233
#define PI                       3.14159265358979323846f
#define SIMPLE_TICK_COUNT        12
#define SIMPLE_DOT_RADIUS        214.0f
#define SIMPLE_TICK_RADIUS       194.0f
#define SIMPLE_DOT_SIZE          16
#define SIMPLE_PULSE_MS          160.0f
#define SIMPLE_POP_COLOR         0xFF7A59u
#define SIMPLE_PILL_BORDER_COLOR 0x3FB99Au

typedef struct {
    uint32_t background_color;
    uint32_t accent_color;
    uint32_t time_color;
    uint32_t date_color;
} m5_simple_palette_t;

/* Keep the first palette active; the full palette table mirrors upstream. */
static const m5_simple_palette_t s_palettes[10] = {
    {0x000000u, 0x63E6BEu, 0xFFFFFFu, 0x0E2C25u}, {0xEEEEEEu, 0x525252u, 0x484848u, 0x525252u},
    {0xC2EFEBu, 0x6A938Fu, 0x566E6Cu, 0x6A938Fu}, {0xEEE0CBu, 0x948063u, 0x6A5E4Du, 0x948063u},
    {0xB1CC74u, 0x668323u, 0x4B5E20u, 0x668323u}, {0x8A89C0u, 0xCBCBFFu, 0xDFDEFFu, 0xCBCBFFu},
    {0xF26419u, 0xFFD3BCu, 0xFFEFE6u, 0xFFD3BCu}, {0xF2D7EEu, 0xA4789Du, 0x83627Eu, 0xA4789Du},
    {0x048A81u, 0x70CFC9u, 0xB1FFFAu, 0x70CFC9u}, {0x9DB4C0u, 0xDCF3FFu, 0xECF8FFu, 0xDCF3FFu},
};

static const char *const s_weekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *const s_month[12]  = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                         "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static lv_obj_t *s_time;
static lv_obj_t *s_date;
static lv_obj_t *s_date_pill;
static lv_obj_t *s_dot;
static lv_obj_t *s_dot_highlight;
static lv_obj_t *s_ring;
static lv_obj_t *s_ticks[SIMPLE_TICK_COUNT];
static lv_obj_t *s_root;

static bool s_angle_initialized;
static float s_angle_unwrapped;
static float s_anim_start;
static float s_anim_target;
static uint32_t s_anim_start_tick;
static bool s_anim_active;
static bool s_pulse_active;
static uint32_t s_pulse_start_tick;
static int s_last_second = -1;
static float s_dot_offset_x;
static float s_dot_offset_y;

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

static float smootherstep(float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static float unwrap_angle(float previous_unwrapped_angle, float next_angle)
{
    float previous_angle = fmodf(previous_unwrapped_angle, 360.0f);
    if (previous_angle < 0.0f) {
        previous_angle += 360.0f;
    }
    float delta = fmodf(next_angle - previous_angle, 360.0f);
    if (delta < -180.0f) {
        delta += 360.0f;
    } else if (delta > 180.0f) {
        delta -= 360.0f;
    }
    return previous_unwrapped_angle + delta;
}

static void apply_dot(float angle_deg)
{
    if (s_dot == NULL) {
        return;
    }
    const float radians = (angle_deg - 90.0f) * PI / 180.0f;
    s_dot_offset_x      = SIMPLE_DOT_RADIUS * cosf(radians);
    s_dot_offset_y      = SIMPLE_DOT_RADIUS * sinf(radians);
    const int32_t x     = lroundf(s_dot_offset_x);
    const int32_t y     = lroundf(s_dot_offset_y);
    lv_obj_set_pos(s_dot, CENTER + x - SIMPLE_DOT_SIZE / 2, CENTER + y - SIMPLE_DOT_SIZE / 2);
}

static void set_target_angle(float angle_deg)
{
    if (!s_angle_initialized) {
        s_angle_initialized = true;
        s_angle_unwrapped   = angle_deg;
        s_anim_start        = angle_deg;
        s_anim_target       = angle_deg;
        s_anim_active       = false;
        apply_dot(angle_deg);
        return;
    }
    const float next_unwrapped = unwrap_angle(s_angle_unwrapped, angle_deg);
    s_angle_unwrapped          = next_unwrapped;
    const uint32_t now         = lv_tick_get();
    float current              = s_anim_target;
    if (s_anim_active) {
        const float progress = clampf((float)(now - s_anim_start_tick) / 300.0f, 0.0f, 1.0f);
        current = s_anim_start + (s_anim_target - s_anim_start) * smootherstep(progress);
    }
    s_anim_start      = current;
    s_anim_target     = next_unwrapped;
    s_anim_start_tick = now;
    s_anim_active     = true;
}

static bool simple_tick(uint32_t now_ms)
{
    bool changed = false;
    if (s_anim_active) {
        const float progress = clampf((float)(now_ms - s_anim_start_tick) / 300.0f, 0.0f, 1.0f);
        const float angle = s_anim_start + (s_anim_target - s_anim_start) * smootherstep(progress);
        apply_dot(angle);
        if (progress >= 1.0f) {
            s_anim_active = false;
        }
        changed = true;
    }
    if (s_pulse_active && s_dot != NULL) {
        const float progress =
            clampf((float)(now_ms - s_pulse_start_tick) / SIMPLE_PULSE_MS, 0.0f, 1.0f);
        const float scale = 1.0f + 0.10f * sinf(progress * PI);
        lv_obj_set_style_transform_scale(s_dot, (int32_t)lroundf(scale * 256.0f), 0);
        if (progress >= 1.0f) {
            s_pulse_active = false;
            lv_obj_set_style_transform_scale(s_dot, 256, 0);
        }
        changed = true;
    }
    return changed;
}

static lv_obj_t *make_simple_tick(lv_obj_t *parent, int index)
{
    const bool major    = (index % 3) == 0;
    const int32_t size  = major ? 9 : 5;
    const float radians = ((float)index * 30.0f - 90.0f) * PI / 180.0f;
    const int32_t x     = lroundf(SIMPLE_TICK_RADIUS * cosf(radians));
    const int32_t y     = lroundf(SIMPLE_TICK_RADIUS * sinf(radians));
    const lv_opa_t opa  = major ? LV_OPA_COVER : (lv_opa_t)166;
    lv_obj_t *tick      = make_panel(parent, size, size, LV_RADIUS_CIRCLE, 0xA0A0A0u, opa);
    lv_obj_align(tick, LV_ALIGN_CENTER, x, y);
    return tick;
}

static lv_obj_t *m5_simple_create(lv_obj_t *parent)
{
    const m5_simple_palette_t *palette = &s_palettes[0];
    lv_obj_t *container =
        make_panel(parent, THEME_SIZE, THEME_SIZE, 0, palette->background_color, LV_OPA_COVER);
    lv_obj_center(container);
    s_root          = container;
    s_time          = NULL;
    s_date          = NULL;
    s_date_pill     = NULL;
    s_dot           = NULL;
    s_dot_highlight = NULL;

    s_ring = lv_obj_create(container);
    lv_obj_remove_style_all(s_ring);
    lv_obj_clear_flag(s_ring, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_ring, 430, 430);
    lv_obj_set_style_radius(s_ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ring, 2, 0);
    lv_obj_set_style_border_color(s_ring, lv_color_hex(palette->accent_color), 0);
    lv_obj_set_style_border_opa(s_ring, (lv_opa_t)46, 0);
    lv_obj_center(s_ring);

    for (int i = 0; i < SIMPLE_TICK_COUNT; ++i) {
        s_ticks[i]       = make_simple_tick(container, i);
        const bool major = (i % 3) == 0;
        lv_obj_set_style_bg_color(
            s_ticks[i], lv_color_hex(major ? SIMPLE_POP_COLOR : palette->accent_color), 0);
        lv_obj_set_style_bg_opa(s_ticks[i], major ? LV_OPA_COVER : (lv_opa_t)166, 0);
    }

    s_time = make_label(container, &CommissionerMedium108, palette->time_color);
    lv_obj_align(s_time, LV_ALIGN_CENTER, 0, -28);

    s_date_pill = make_panel(container, 200, 36, 18, palette->accent_color, LV_OPA_COVER);
    lv_obj_set_style_border_width(s_date_pill, 2, 0);
    lv_obj_set_style_border_color(s_date_pill, lv_color_hex(SIMPLE_PILL_BORDER_COLOR), 0);
    lv_obj_set_style_border_opa(s_date_pill, LV_OPA_COVER, 0);
    lv_obj_align(s_date_pill, LV_ALIGN_CENTER, 0, 70);
    s_date = make_label(s_date_pill, &lv_font_montserrat_24, palette->date_color);
    lv_obj_set_style_text_letter_space(s_date, 1, 0);
    lv_obj_center(s_date);

    s_dot = make_panel(container, SIMPLE_DOT_SIZE, SIMPLE_DOT_SIZE, LV_RADIUS_CIRCLE,
                       SIMPLE_POP_COLOR, LV_OPA_COVER);
    lv_obj_set_style_transform_pivot_x(s_dot, SIMPLE_DOT_SIZE / 2, 0);
    lv_obj_set_style_transform_pivot_y(s_dot, SIMPLE_DOT_SIZE / 2, 0);
    s_dot_highlight = make_panel(s_dot, 4, 4, LV_RADIUS_CIRCLE, 0xFFFFFFu, LV_OPA_COVER);
    lv_obj_align(s_dot_highlight, LV_ALIGN_TOP_LEFT, 3, 3);

    s_angle_initialized = false;
    s_angle_unwrapped   = 0.0f;
    s_anim_start        = 0.0f;
    s_anim_target       = 0.0f;
    s_anim_start_tick   = lv_tick_get();
    s_anim_active       = false;
    s_pulse_active      = false;
    s_pulse_start_tick  = 0;
    s_last_second       = -1;
    apply_dot(0.0f);
    return container;
}

static bool m5_simple_update(const struct tm *tm)
{
    char time_text[8];
    char date_text[32];
    snprintf(time_text, sizeof(time_text), "%02d:%02d", tm->tm_hour, tm->tm_min);
    snprintf(date_text, sizeof(date_text), "%s \xE2\x80\xA2 %02d %s", s_weekday[tm->tm_wday % 7],
             tm->tm_mday, s_month[tm->tm_mon % 12]);
    const bool time_changed = clock_theme_set_label_text(s_time, time_text);
    const bool date_changed = clock_theme_set_label_text(s_date, date_text);
    if (tm->tm_sec != s_last_second) {
        s_last_second      = tm->tm_sec;
        s_pulse_start_tick = lv_tick_get();
        s_pulse_active     = true;
    }
    set_target_angle((float)(tm->tm_sec * 6));
    return time_changed || date_changed;
}

const clock_theme_t g_clock_theme_m5_simple = {
    .name   = "m5_simple",
    .create = m5_simple_create,
    .update = m5_simple_update,
    .tick   = simple_tick,
};
