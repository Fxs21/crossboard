#include "status_bar.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "hal/hal_clock.h"
#include "hal/hal_display.h"
#include "hal/hal_gps.h"
#include "hal/hal_power.h"
#include "log.h"
#include "resource/resource_pool.h"

#define TAG "status_bar"

#define BAR_HEIGHT 25
/* Charged part inside the transparent cavity of the 36x21 horizontal battery. */
#define BATT_FILL_LEFT         8
#define BATT_FILL_TOP          6
#define BATT_FILL_WIDTH        18
#define BATT_FILL_HEIGHT       9
#define BATT_USAGE_MIN_PERCENT 0
#define BATT_USAGE_MAX_PERCENT 100

#define ROUND_BAR_WIDTH   196
#define ROUND_BAR_HEIGHT  30
#define ROUND_BAR_Y       34
#define ROUND_BAR_RADIUS  10
#define ROUND_ICON_SAT_X  11
#define ROUND_ICON_BATT_X (-38)
#define RECT_ICON_SAT_X   14
#define RECT_ICON_BATT_X  (-35)
#define ICON_LABEL_GAP    5
#define ICON_Y_OFS        (-1)

#define BAR_BG_OPA           LV_OPA_30
#define BAR_BORDER_WIDTH     1
#define BAR_BORDER_OPA       LV_OPA_20
#define BAR_ANIM_TIME        500
#define BAR_HIDE_TIMEOUT_MS  3000
#define TOUCH_POLL_PERIOD_MS 20
#define BATTERY_ANIM_TIME    1000
#define BATTERY_BLINK_DELAY  500
#define BATTERY_BLINK_TIME   500
#define TICK_PERIOD_MS       1000

#define LABEL_FONT_ROUND "bahnschrift_22"
#define LABEL_FONT_RECT  "bahnschrift_17"

typedef struct status_bar_ctx_t status_bar_ctx_t;

struct status_bar_ctx_t {
    lv_obj_t *cont;
    lv_obj_t *img_sat;
    lv_obj_t *label_sat;
    lv_obj_t *label_clock;
    lv_obj_t *img_batt;
    lv_obj_t *obj_usage;
    lv_obj_t *label_batt;
    account_t *account;
    hal_clock_info_t clock;
    hal_power_info_t power;
    hal_gps_info_t gps;
    bool has_clock;
    bool has_power;
    bool has_gps;
    bool is_charging_anim_active;
    int32_t shown_y;
    int32_t hidden_y;
    int32_t current_y;
    bool visible;
    bool animating;
    bool pointer_touched;
    bool ignore_press_until_release;
    const char *page_name;
    const char *last_logged_page;
    uint32_t last_touch_tick;
    lv_timer_t *touch_timer;
    lv_timer_t *hide_timer;
};

static status_bar_ctx_t s_ctx;

static void battery_set_width(void *var, int32_t value)
{
    lv_obj_set_width((lv_obj_t *)var, value);
}

static void battery_set_opacity(void *var, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void status_bar_set_y(void *var, int32_t value)
{
    s_ctx.current_y = value;
    lv_obj_set_y((lv_obj_t *)var, value);
}

static void hide_timer_stop(void);

static void hide_timer_stop(void)
{
    if (s_ctx.hide_timer != NULL) {
        lv_timer_delete(s_ctx.hide_timer);
        s_ctx.hide_timer = NULL;
    }
}

static void hide_timer_restart(void);
static void on_hide_timeout(lv_timer_t *timer);

static bool pointer_is_pressed(void)
{
    for (lv_indev_t *indev = lv_indev_get_next(NULL); indev != NULL;
         indev             = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER &&
            lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED) {
            return true;
        }
    }
    return false;
}

static void apply_style(status_bar_style_t style)
{
    if (style == STATUS_BAR_STYLE_BLACK) {
        lv_obj_add_state(s_ctx.cont, LV_STATE_USER_1);
    } else {
        lv_obj_clear_state(s_ctx.cont, LV_STATE_USER_1);
    }

    lv_obj_set_style_text_color(s_ctx.label_sat, lv_color_white(), 0);
    lv_obj_set_style_text_color(s_ctx.label_clock, lv_color_white(), 0);
    lv_obj_set_style_text_color(s_ctx.label_batt, lv_color_white(), 0);

    lv_obj_t *icons[] = {s_ctx.img_sat, s_ctx.img_batt};
    for (size_t i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
        if (icons[i] == NULL) {
            continue;
        }
        lv_obj_set_style_image_recolor(icons[i], lv_color_black(), 0);
        lv_obj_set_style_image_recolor_opa(icons[i], LV_OPA_TRANSP, 0);
    }
    lv_obj_set_style_bg_color(s_ctx.obj_usage, lv_color_white(), 0);
}

static void battery_charging_anim_start(lv_obj_t *obj);

static void battery_blink_finish(lv_anim_t *anim)
{
    lv_obj_t *obj = (lv_obj_t *)lv_anim_get_user_data(anim);
    battery_set_opacity(obj, LV_OPA_COVER);
    battery_charging_anim_start(obj);
}

static void battery_charge_fill_finish(lv_anim_t *anim)
{
    lv_obj_t *obj = (lv_obj_t *)anim->var;
    lv_anim_t blink;

    lv_anim_init(&blink);
    lv_anim_set_var(&blink, obj);
    lv_anim_set_exec_cb(&blink, battery_set_opacity);
    lv_anim_set_user_data(&blink, obj);
    lv_anim_set_ready_cb(&blink, battery_blink_finish);
    lv_anim_set_values(&blink, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_early_apply(&blink, true);
    lv_anim_set_delay(&blink, BATTERY_BLINK_DELAY);
    lv_anim_set_time(&blink, BATTERY_BLINK_TIME);
    lv_anim_start(&blink);
}

static void battery_charging_anim_start(lv_obj_t *obj)
{
    lv_anim_t anim;

    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_exec_cb(&anim, battery_set_width);
    lv_anim_set_user_data(&anim, obj);
    lv_obj_set_width(obj, 0);
    lv_anim_set_values(&anim, 0, BATT_FILL_WIDTH);
    lv_anim_set_time(&anim, BATTERY_ANIM_TIME);
    lv_anim_set_ready_cb(&anim, battery_charge_fill_finish);
    lv_anim_start(&anim);
}

static bool battery_is_usable(const hal_power_info_t *power)
{
    return power->valid && power->battery_present && power->percent >= BATT_USAGE_MIN_PERCENT &&
           power->percent <= BATT_USAGE_MAX_PERCENT;
}

static bool battery_is_charging(const hal_power_info_t *power)
{
    return battery_is_usable(power) && power->power_state == HAL_POWER_STATE_CHARGING &&
           power->charge_state != HAL_POWER_CHARGE_DONE;
}

static void battery_charging_stop(void)
{
    if (!s_ctx.is_charging_anim_active) {
        return;
    }
    lv_anim_delete(s_ctx.obj_usage, NULL);
    battery_set_opacity(s_ctx.obj_usage, LV_OPA_COVER);
    s_ctx.is_charging_anim_active = false;
}

static void refresh_battery(void)
{
    const bool usable     = battery_is_usable(&s_ctx.power);
    const bool charging   = battery_is_charging(&s_ctx.power);
    const int32_t percent = usable ? s_ctx.power.percent : 0;

    if (usable) {
        lv_label_set_text_fmt(s_ctx.label_batt, "%d", (int)percent);
    } else {
        lv_label_set_text(s_ctx.label_batt, "--");
    }

    if (charging) {
        if (!s_ctx.is_charging_anim_active) {
            s_ctx.is_charging_anim_active = true;
            battery_charging_anim_start(s_ctx.obj_usage);
        }
        return;
    }

    battery_charging_stop();

    const lv_coord_t width =
        lv_map(percent, BATT_USAGE_MIN_PERCENT, BATT_USAGE_MAX_PERCENT, 0, BATT_FILL_WIDTH);
    lv_obj_set_width(s_ctx.obj_usage, width);
}

static void refresh_display(void)
{
    if (s_ctx.has_gps) {
        if (s_ctx.gps.is_valid) {
            lv_label_set_text_fmt(s_ctx.label_sat, "%d", (int)s_ctx.gps.satellites);
        } else {
            lv_label_set_text(s_ctx.label_sat, "--");
        }
    }
    if (s_ctx.has_clock) {
        if (s_ctx.clock.valid) {
            lv_label_set_text_fmt(s_ctx.label_clock, "%02d:%02d", s_ctx.clock.hour,
                                  s_ctx.clock.minute);
        } else {
            lv_label_set_text(s_ctx.label_clock, "--:--");
        }
    }
    if (s_ctx.has_power) {
        refresh_battery();
    }
}

static void on_timer(lv_timer_t *timer)
{
    (void)timer;

    /* GPS is also published every second, but a pull here covers the case
     * where the GPS node has no subscribers pushing to this account. */
    if (account_pull(s_ctx.account, "GPS", &s_ctx.gps, sizeof(s_ctx.gps)) == ACCOUNT_OK) {
        s_ctx.has_gps = true;
        refresh_display();
    }
}

static void on_hide_finish(lv_anim_t *anim)
{
    lv_obj_add_flag((lv_obj_t *)lv_anim_get_user_data(anim), LV_OBJ_FLAG_HIDDEN);
    s_ctx.visible   = false;
    s_ctx.animating = false;
}

static void on_show_finish(lv_anim_t *anim)
{
    (void)anim;
    s_ctx.animating = false;
    if (s_ctx.visible && s_ctx.hide_timer == NULL) {
        hide_timer_restart();
    }
}

static void appear_update(bool appear)
{
    lv_anim_delete(s_ctx.cont, status_bar_set_y);
    hide_timer_stop();
    s_ctx.animating = true;
    const int32_t start_y =
        appear ? (s_ctx.visible ? s_ctx.current_y : s_ctx.hidden_y) : s_ctx.current_y;
    if (appear) {
        s_ctx.visible = true;
        lv_obj_clear_flag(s_ctx.cont, LV_OBJ_FLAG_HIDDEN);
    }
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, s_ctx.cont);
    lv_anim_set_values(&anim, start_y, appear ? s_ctx.shown_y : s_ctx.hidden_y);
    lv_anim_set_time(&anim, BAR_ANIM_TIME);
    lv_anim_set_delay(&anim, 0);
    lv_anim_set_exec_cb(&anim, status_bar_set_y);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_set_early_apply(&anim, true);
    lv_anim_set_user_data(&anim, s_ctx.cont);
    if (!appear) {
        lv_anim_set_ready_cb(&anim, on_hide_finish);
    } else {
        lv_anim_set_ready_cb(&anim, on_show_finish);
    }
    lv_anim_start(&anim);
}

static void hide_timer_restart(void)
{
    hide_timer_stop();
    s_ctx.hide_timer = lv_timer_create(on_hide_timeout, BAR_HIDE_TIMEOUT_MS, NULL);
}

static void on_hide_timeout(lv_timer_t *timer)
{
    if (timer != s_ctx.hide_timer) {
        return;
    }
    /* The timer is one-shot: remove it before deciding whether to hide again.
     * Leaving it alive keeps firing every period and hides a freshly shown bar. */
    hide_timer_stop();
    if (!s_ctx.visible || s_ctx.animating) {
        return;
    }
    if (pointer_is_pressed()) {
        hide_timer_restart();
        return;
    }
    LOG_I(TAG, "StatusBar idle timeout, hiding");
    appear_update(false);
}

static void on_touch_poll(lv_timer_t *timer)
{
    (void)timer;
    page_t *top           = pm_top(&g_pm);
    const char *page_name = top != NULL ? top->name : NULL;
    const bool pressed    = pointer_is_pressed();

    if (page_name != s_ctx.page_name) {
        const bool boot_arrival = s_ctx.page_name != NULL &&
                                  strcmp(s_ctx.page_name, "Startup") == 0 && page_name != NULL &&
                                  strcmp(page_name, "Dialplate") == 0 && s_ctx.visible;
        s_ctx.page_name                  = page_name;
        s_ctx.pointer_touched            = pressed;
        s_ctx.ignore_press_until_release = pressed;
        if (!boot_arrival) {
            /* A page switch starts a new immersion context: drop any visible bar
             * without waking it, and ignore the press that caused the switch. */
            hide_timer_stop();
            if (s_ctx.visible || s_ctx.animating) {
                LOG_I(TAG, "StatusBar hidden on page change to %s",
                      page_name != NULL ? page_name : "(none)");
                appear_update(false);
            }
        } else if (!pressed) {
            hide_timer_restart();
        }
        return;
    }

    if (pressed) {
        if (!s_ctx.pointer_touched) {
            s_ctx.pointer_touched = true;
            const bool armed      = !s_ctx.ignore_press_until_release;
            const bool on_home    = page_name != NULL && strcmp(page_name, "Dialplate") == 0;
            /* Show as soon as a fresh press lands on the main screen. Do not
             * wait for release: touch-down is the user's request to peek. */
            if (armed && on_home && !g_pm.is_switch_req && g_pm.busy_count == 0) {
                const bool need_show   = !s_ctx.visible || s_ctx.animating;
                const bool was_visible = s_ctx.visible;
                if (need_show) {
                    appear_update(true);
                    if (!was_visible) {
                        LOG_I(TAG, "StatusBar shown by touch");
                    }
                }
            }
        }
        /* While the finger is down the idle countdown is paused. */
        hide_timer_stop();
        s_ctx.last_touch_tick = lv_tick_get();
    } else if (s_ctx.pointer_touched) {
        s_ctx.pointer_touched            = false;
        s_ctx.ignore_press_until_release = false;
        if (s_ctx.visible) {
            hide_timer_restart();
        }
    }
}

static int on_data_event(account_t *account, account_event_param_t *param)
{
    (void)account;

    if (param->event == ACCOUNT_EVENT_PUB_PUBLISH) {
        if (strcmp(param->tran->id, "Clock") == 0 && param->size == sizeof(s_ctx.clock)) {
            memcpy(&s_ctx.clock, param->data, sizeof(s_ctx.clock));
            s_ctx.has_clock = true;
        } else if (strcmp(param->tran->id, "Power") == 0 && param->size == sizeof(s_ctx.power)) {
            memcpy(&s_ctx.power, param->data, sizeof(s_ctx.power));
            s_ctx.has_power = true;
        } else if (strcmp(param->tran->id, "GPS") == 0 && param->size == sizeof(s_ctx.gps)) {
            memcpy(&s_ctx.gps, param->data, sizeof(s_ctx.gps));
            s_ctx.has_gps = true;
        } else {
            return ACCOUNT_ERR_UNSUPPORTED;
        }
        refresh_display();
        return ACCOUNT_OK;
    }

    if (param->event != ACCOUNT_EVENT_NOTIFY) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }
    if (param->size != sizeof(status_bar_info_t)) {
        return ACCOUNT_ERR_SIZE;
    }

    const status_bar_info_t *info = (const status_bar_info_t *)param->data;
    switch (info->cmd) {
    case STATUS_BAR_CMD_APPEAR:
        appear_update(info->param.appear);
        if (info->param.appear) {
            hide_timer_restart();
        } else {
            hide_timer_stop();
        }
        LOG_I(TAG, "StatusBar %s", info->param.appear ? "shown" : "hidden");
        return ACCOUNT_OK;
    case STATUS_BAR_CMD_SET_STYLE:
        apply_style(info->param.style);
        return ACCOUNT_OK;
    default:
        return ACCOUNT_ERR_UNSUPPORTED;
    }
}

static void styles_init(lv_style_t *label_style, bool round)
{
    lv_obj_set_style_bg_opa(s_ctx.cont, LV_OPA_TRANSP, LV_STATE_DEFAULT);

    lv_obj_set_style_bg_opa(s_ctx.cont, BAR_BG_OPA, LV_STATE_USER_1);
    lv_obj_set_style_bg_color(s_ctx.cont, lv_color_black(), LV_STATE_USER_1);
    lv_obj_set_style_radius(s_ctx.cont, round ? ROUND_BAR_RADIUS : 0, LV_STATE_USER_1);
    lv_obj_set_style_border_width(s_ctx.cont, BAR_BORDER_WIDTH, LV_STATE_USER_1);
    lv_obj_set_style_border_color(s_ctx.cont, lv_color_white(), LV_STATE_USER_1);
    lv_obj_set_style_border_opa(s_ctx.cont, BAR_BORDER_OPA, LV_STATE_USER_1);

    lv_style_init(label_style);
    lv_style_set_text_color(label_style, lv_color_white());
    lv_style_set_text_font(label_style,
                           resource_pool_get_font(round ? LABEL_FONT_ROUND : LABEL_FONT_RECT));
}

static void battery_usage_create(void)
{
    s_ctx.obj_usage = lv_obj_create(s_ctx.img_batt);
    lv_obj_remove_style_all(s_ctx.obj_usage);
    lv_obj_set_style_bg_color(s_ctx.obj_usage, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(s_ctx.obj_usage, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(s_ctx.obj_usage, LV_OPA_COVER, 0);
    lv_obj_set_size(s_ctx.obj_usage, BATT_FILL_WIDTH, BATT_FILL_HEIGHT);
    lv_obj_set_pos(s_ctx.obj_usage, BATT_FILL_LEFT, BATT_FILL_TOP);
    lv_obj_set_width(s_ctx.obj_usage, 0);
}

static void battery_init(lv_style_t *label_style, bool round)
{
    const lv_img_dsc_t *battery_image = resource_pool_get_image("battery");

    s_ctx.img_batt = lv_img_create(s_ctx.cont);
    lv_img_set_src(s_ctx.img_batt, battery_image);
    lv_obj_align(s_ctx.img_batt, LV_ALIGN_RIGHT_MID, round ? ROUND_ICON_BATT_X : RECT_ICON_BATT_X,
                 0);
    if (battery_image != NULL) {
        lv_obj_set_size(s_ctx.img_batt, battery_image->header.w, battery_image->header.h);
    }

    battery_usage_create();

    s_ctx.label_batt = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_batt, label_style, 0);
    lv_obj_align_to(s_ctx.label_batt, s_ctx.img_batt, LV_ALIGN_OUT_RIGHT_MID, ICON_LABEL_GAP, 0);
    lv_label_set_text(s_ctx.label_batt, "--");
}

static void satellite_init(lv_style_t *label_style, bool round)
{
    s_ctx.img_sat = lv_img_create(s_ctx.cont);
    lv_img_set_src(s_ctx.img_sat, resource_pool_get_image("satellite"));
    lv_obj_align(s_ctx.img_sat, LV_ALIGN_LEFT_MID, round ? ROUND_ICON_SAT_X : RECT_ICON_SAT_X, 0);

    s_ctx.label_sat = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_sat, label_style, 0);
    lv_obj_align_to(s_ctx.label_sat, s_ctx.img_sat, LV_ALIGN_OUT_RIGHT_MID, ICON_LABEL_GAP, 0);
    lv_label_set_text(s_ctx.label_sat, "--");
}

static void clock_init(lv_style_t *label_style)
{
    s_ctx.label_clock = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_clock, label_style, 0);
    lv_label_set_text(s_ctx.label_clock, "--:--");
    lv_obj_center(s_ctx.label_clock);
}

static void bar_geometry_init(const hal_display_info_t *display)
{
    s_ctx.cont = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_ctx.cont);
    if (display->is_round) {
        lv_obj_set_size(s_ctx.cont, ROUND_BAR_WIDTH, ROUND_BAR_HEIGHT);
        lv_obj_align(s_ctx.cont, LV_ALIGN_TOP_MID, 0, ROUND_BAR_Y);
        s_ctx.shown_y  = ROUND_BAR_Y;
        s_ctx.hidden_y = -ROUND_BAR_HEIGHT;
    } else {
        lv_obj_set_size(s_ctx.cont, LV_HOR_RES, BAR_HEIGHT);
        lv_obj_set_pos(s_ctx.cont, 0, -BAR_HEIGHT);
        s_ctx.shown_y  = 0;
        s_ctx.hidden_y = -BAR_HEIGHT;
    }
}

void status_bar_init(data_center_t *dc)
{
    memset(&s_ctx, 0, sizeof(s_ctx));

    s_ctx.account = account_create(dc, "StatusBar", 0, NULL);
    if (s_ctx.account == NULL) {
        LOG_E(TAG, "cannot create StatusBar account");
        return;
    }

    account_subscribe(s_ctx.account, "GPS");
    account_subscribe(s_ctx.account, "Clock");
    account_subscribe(s_ctx.account, "Power");
    account_set_callback(s_ctx.account, on_data_event);

    hal_display_info_t display;
    hal_display_get_info(&display);
    const bool round = display.is_round != 0;

    bar_geometry_init(&display);

    static lv_style_t label_style;
    styles_init(&label_style, round);

    satellite_init(&label_style, round);
    clock_init(&label_style);
    battery_init(&label_style, round);

    apply_style(STATUS_BAR_STYLE_TRANSP);
    lv_obj_add_flag(s_ctx.cont, LV_OBJ_FLAG_HIDDEN);
    s_ctx.visible                    = false;
    s_ctx.animating                  = false;
    s_ctx.pointer_touched            = false;
    s_ctx.ignore_press_until_release = false;
    s_ctx.page_name                  = NULL;
    s_ctx.last_logged_page           = NULL;
    s_ctx.current_y                  = s_ctx.hidden_y;

    lv_timer_t *timer = lv_timer_create(on_timer, TICK_PERIOD_MS, NULL);
    lv_timer_ready(timer);
    s_ctx.touch_timer = lv_timer_create(on_touch_poll, TOUCH_POLL_PERIOD_MS, NULL);

    LOG_I(TAG, "StatusBar initialised");
}
