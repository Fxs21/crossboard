#pragma once

#include <lvgl.h>

typedef struct dialplate_sub_info_t dialplate_sub_info_t;

struct dialplate_sub_info_t {
    lv_obj_t *cont;
    lv_obj_t *label_value;
    lv_obj_t *label_unit;
};

typedef struct dialplate_view_t dialplate_view_t;

struct dialplate_view_t {
    struct {
        lv_obj_t *cont;
        lv_obj_t *label_speed;
        lv_obj_t *label_unit;
    } top_info;

    struct {
        lv_obj_t *cont;
        dialplate_sub_info_t grp[4];
    } bottom_info;

    struct {
        lv_obj_t *cont;
        lv_obj_t *btn_map;
        lv_obj_t *btn_rec;
        lv_obj_t *btn_menu;
        lv_obj_t *btn_brightness;
    } btn_cont;

    lv_anim_timeline_t *anim_timeline;
};

void dialplate_view_create(dialplate_view_t *view, lv_obj_t *root);
void dialplate_view_appear_animation_start(dialplate_view_t *view);
void dialplate_view_delete(dialplate_view_t *view);
