#include "status_bar.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "hal/hal_clock.h"
#include "hal/hal_display.h"
#include "hal/hal_gps.h"
#include "hal/hal_power.h"
#include "log.h"
#include "resource/resource_pool.h"

#define TAG        "status_bar"
#define BAR_HEIGHT 25

#define BATT_USAGE_H_OFFSET 6
#define BATT_USAGE_W_OFFSET 4

#define ROUND_BAR_WIDTH           240
#define ROUND_BAR_HEIGHT          30
#define ROUND_BAR_Y               34
#define TOP_BACKDROP_ROUND_HEIGHT 120
#define TOP_BACKDROP_RECT_HEIGHT  64
#define TOP_BACKDROP_OPA          LV_OPA_90

typedef struct status_bar_ctx_t status_bar_ctx_t;

struct status_bar_ctx_t {
    lv_obj_t *backdrop;
    lv_obj_t *cont;
    lv_obj_t *img_sat;
    lv_obj_t *label_sat;
    lv_obj_t *img_sd;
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
    status_bar_style_t current_style;
    int32_t shown_y;
    int32_t hidden_y;
};

static status_bar_ctx_t s_ctx;

static void apply_style(status_bar_style_t style)
{
    s_ctx.current_style = style;

    if (style == STATUS_BAR_STYLE_BLACK) {
        lv_obj_add_state(s_ctx.cont, LV_STATE_USER_1);
    } else {
        lv_obj_clear_state(s_ctx.cont, LV_STATE_USER_1);
    }

    const bool light = style == STATUS_BAR_STYLE_LIGHT;
    if (s_ctx.backdrop != NULL) {
        if (light && !lv_obj_has_flag(s_ctx.cont, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(s_ctx.backdrop, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_ctx.backdrop, LV_OBJ_FLAG_HIDDEN);
        }
    }

    const lv_color_t fg        = light ? lv_color_black() : lv_color_white();
    const lv_opa_t recolor_opa = light ? LV_OPA_COVER : LV_OPA_TRANSP;

    lv_obj_set_style_text_color(s_ctx.label_sat, fg, 0);
    lv_obj_set_style_text_color(s_ctx.label_clock, fg, 0);
    lv_obj_set_style_text_color(s_ctx.label_batt, fg, 0);

    lv_obj_t *icons[] = {s_ctx.img_sat, s_ctx.img_sd, s_ctx.img_batt};
    for (size_t i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
        if (icons[i] == NULL) {
            continue;
        }
        lv_obj_set_style_image_recolor(icons[i], lv_color_black(), 0);
        lv_obj_set_style_image_recolor_opa(icons[i], recolor_opa, 0);
    }
    lv_obj_set_style_bg_color(s_ctx.obj_usage, fg, 0);
}

static void sb_set_y(void *var, int32_t value)
{
    lv_obj_set_y((lv_obj_t *)var, value);
}

static void batt_anim_set_height(void *var, int32_t value)
{
    lv_obj_set_height((lv_obj_t *)var, value);
}

static void batt_usage_set_opa(void *var, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void batt_charging_anim_start(lv_obj_t *obj);

static void batt_anim_opa_finish(lv_anim_t *anim)
{
    lv_obj_t *obj = (lv_obj_t *)lv_anim_get_user_data(anim);
    batt_usage_set_opa(obj, LV_OPA_COVER);
    batt_charging_anim_start(obj);
}

static void batt_height_finish(lv_anim_t *anim)
{
    lv_obj_t *obj = (lv_obj_t *)anim->var;
    lv_anim_t opa_anim;

    lv_anim_init(&opa_anim);
    lv_anim_set_var(&opa_anim, obj);
    lv_anim_set_exec_cb(&opa_anim, batt_usage_set_opa);
    lv_anim_set_user_data(&opa_anim, obj);
    lv_anim_set_ready_cb(&opa_anim, batt_anim_opa_finish);
    lv_anim_set_values(&opa_anim, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_early_apply(&opa_anim, true);
    lv_anim_set_delay(&opa_anim, 500);
    lv_anim_set_time(&opa_anim, 500);
    lv_anim_start(&opa_anim);
}

static void batt_charging_anim_start(lv_obj_t *obj)
{
    lv_anim_t anim;

    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_exec_cb(&anim, batt_anim_set_height);
    lv_anim_set_user_data(&anim, obj);
    lv_anim_set_values(&anim, 0, lv_obj_get_style_height(s_ctx.img_batt, 0) - BATT_USAGE_H_OFFSET);
    lv_anim_set_time(&anim, 1000);
    lv_anim_set_ready_cb(&anim, batt_height_finish);
    lv_anim_start(&anim);
}

static void refresh_battery(void)
{
    const bool usable = s_ctx.power.valid && s_ctx.power.battery_present &&
                        s_ctx.power.percent >= 0 && s_ctx.power.percent <= 100;
    const bool charging = usable && s_ctx.power.power_state == HAL_POWER_STATE_CHARGING &&
                          s_ctx.power.charge_state != HAL_POWER_CHARGE_DONE;
    int32_t percent = usable ? s_ctx.power.percent : 0;

    if (usable) {
        lv_label_set_text_fmt(s_ctx.label_batt, "%d", (int)percent);
    } else {
        lv_label_set_text(s_ctx.label_batt, "--");
    }

    if (charging) {
        if (!s_ctx.is_charging_anim_active) {
            s_ctx.is_charging_anim_active = true;
            batt_charging_anim_start(s_ctx.obj_usage);
        }
        return;
    }

    if (s_ctx.is_charging_anim_active) {
        lv_anim_delete(s_ctx.obj_usage, NULL);
        batt_usage_set_opa(s_ctx.obj_usage, LV_OPA_COVER);
        s_ctx.is_charging_anim_active = false;
    }

    const lv_coord_t height = lv_map(
        percent, 0, 100, 0, lv_obj_get_style_height(s_ctx.img_batt, 0) - BATT_USAGE_H_OFFSET);
    lv_obj_set_height(s_ctx.obj_usage, height);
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

    if (account_pull(s_ctx.account, "GPS", &s_ctx.gps, sizeof(s_ctx.gps)) == ACCOUNT_OK) {
        s_ctx.has_gps = true;
        refresh_display();
    }
}

static void on_hide_finish(lv_anim_t *anim)
{
    lv_obj_add_flag((lv_obj_t *)lv_anim_get_user_data(anim), LV_OBJ_FLAG_HIDDEN);
    if (s_ctx.backdrop != NULL) {
        lv_obj_add_flag(s_ctx.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

static void appear_update(bool appear)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, s_ctx.cont);
    lv_anim_set_values(&anim, appear ? s_ctx.hidden_y : s_ctx.shown_y,
                       appear ? s_ctx.shown_y : s_ctx.hidden_y);
    lv_anim_set_time(&anim, 500);
    lv_anim_set_delay(&anim, appear ? 1000 : 0);
    lv_anim_set_exec_cb(&anim, sb_set_y);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_set_early_apply(&anim, true);
    if (!appear) {
        lv_anim_set_user_data(&anim, s_ctx.cont);
        lv_anim_set_ready_cb(&anim, on_hide_finish);
    } else {
        lv_obj_clear_flag(s_ctx.cont, LV_OBJ_FLAG_HIDDEN);
        if (s_ctx.current_style == STATUS_BAR_STYLE_LIGHT && s_ctx.backdrop != NULL) {
            lv_obj_clear_flag(s_ctx.backdrop, LV_OBJ_FLAG_HIDDEN);
        }
    }
    lv_anim_start(&anim);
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

    lv_obj_set_style_bg_opa(s_ctx.cont, LV_OPA_60, LV_STATE_USER_1);
    lv_obj_set_style_bg_color(s_ctx.cont, lv_color_black(), LV_STATE_USER_1);
    lv_obj_set_style_shadow_color(s_ctx.cont, lv_color_black(), LV_STATE_USER_1);
    lv_obj_set_style_shadow_width(s_ctx.cont, 10, LV_STATE_USER_1);

    lv_style_init(label_style);
    lv_style_set_text_color(label_style, lv_color_white());
    lv_style_set_text_font(label_style,
                           resource_pool_get_font(round ? "bahnschrift_22" : "bahnschrift_17"));
}

static void sd_image_init(void)
{
    s_ctx.img_sd = lv_img_create(s_ctx.cont);
    lv_img_set_src(s_ctx.img_sd, resource_pool_get_image("sd_card"));
    lv_obj_align(s_ctx.img_sd, LV_ALIGN_LEFT_MID, 55, -1);
    lv_obj_set_style_translate_y(s_ctx.img_sd, -BAR_HEIGHT, LV_STATE_DISABLED);

    static lv_style_transition_dsc_t transition;
    static const lv_style_prop_t props[] = {LV_STYLE_TRANSLATE_Y, LV_STYLE_PROP_INV};
    lv_style_transition_dsc_init(&transition, props, lv_anim_path_overshoot, 100, 0, NULL);
    lv_obj_set_style_transition(s_ctx.img_sd, &transition, LV_STATE_DISABLED);
    lv_obj_set_style_transition(s_ctx.img_sd, &transition, LV_STATE_DEFAULT);
}

static void battery_init(lv_style_t *label_style, bool round)
{
    const lv_img_dsc_t *battery_image = resource_pool_get_image("battery");

    s_ctx.img_batt = lv_img_create(s_ctx.cont);
    lv_img_set_src(s_ctx.img_batt, battery_image);
    lv_obj_align(s_ctx.img_batt, LV_ALIGN_RIGHT_MID, round ? -45 : -35, 0);
    if (battery_image != NULL) {
        lv_obj_set_size(s_ctx.img_batt, battery_image->header.w, battery_image->header.h);
    }

    s_ctx.obj_usage = lv_obj_create(s_ctx.img_batt);
    lv_obj_remove_style_all(s_ctx.obj_usage);
    lv_obj_set_style_bg_color(s_ctx.obj_usage, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(s_ctx.obj_usage, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(s_ctx.obj_usage, LV_OPA_COVER, 0);
    lv_obj_set_size(s_ctx.obj_usage,
                    battery_image != NULL ? battery_image->header.w - BATT_USAGE_W_OFFSET : 10,
                    battery_image != NULL ? battery_image->header.h - BATT_USAGE_H_OFFSET : 10);
    lv_obj_align(s_ctx.obj_usage, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_set_height(s_ctx.obj_usage, 0);

    s_ctx.label_batt = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_batt, label_style, 0);
    lv_obj_align_to(s_ctx.label_batt, s_ctx.img_batt, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_label_set_text(s_ctx.label_batt, "--");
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

    s_ctx.backdrop = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_ctx.backdrop);
    lv_obj_clear_flag(s_ctx.backdrop, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_ctx.backdrop, LV_OBJ_FLAG_USER_1);
    lv_obj_set_size(s_ctx.backdrop, LV_HOR_RES,
                    display.is_round ? TOP_BACKDROP_ROUND_HEIGHT : TOP_BACKDROP_RECT_HEIGHT);
    lv_obj_align(s_ctx.backdrop, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(s_ctx.backdrop, lv_color_white(), 0);
    lv_obj_set_style_bg_grad_color(s_ctx.backdrop, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(s_ctx.backdrop, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(s_ctx.backdrop, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_main_opa(s_ctx.backdrop, TOP_BACKDROP_OPA, 0);
    lv_obj_set_style_bg_grad_opa(s_ctx.backdrop, LV_OPA_TRANSP, 0);

    s_ctx.cont = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_ctx.cont);
    if (display.is_round) {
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

    static lv_style_t label_style;
    styles_init(&label_style, display.is_round != 0);

    s_ctx.img_sat = lv_img_create(s_ctx.cont);
    lv_img_set_src(s_ctx.img_sat, resource_pool_get_image("satellite"));
    lv_obj_align(s_ctx.img_sat, LV_ALIGN_LEFT_MID, display.is_round ? 22 : 14, 0);

    s_ctx.label_sat = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_sat, &label_style, 0);
    lv_obj_align_to(s_ctx.label_sat, s_ctx.img_sat, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_label_set_text(s_ctx.label_sat, "--");

    sd_image_init();

    s_ctx.label_clock = lv_label_create(s_ctx.cont);
    lv_obj_add_style(s_ctx.label_clock, &label_style, 0);
    lv_label_set_text(s_ctx.label_clock, "--:--");
    lv_obj_center(s_ctx.label_clock);

    battery_init(&label_style, display.is_round != 0);

    apply_style(STATUS_BAR_STYLE_TRANSP);
    lv_obj_add_flag(s_ctx.cont, LV_OBJ_FLAG_HIDDEN);

    lv_timer_t *timer = lv_timer_create(on_timer, 1000, NULL);
    lv_timer_ready(timer);

    LOG_I(TAG, "StatusBar initialised");
}
