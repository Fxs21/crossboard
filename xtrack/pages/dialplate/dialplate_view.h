/**
 * @file  dialplate_view.h
 * @brief Home screen view -- debug panel on the left and arc of page entries on the right
 */
#pragma once

#include <lvgl.h>
#include <stdint.h>

typedef struct dialplate_view_t dialplate_view_t;

struct dialplate_view_t {
    struct {
        lv_obj_t *cont;
        lv_obj_t *label_tag;
        lv_obj_t *label_time;
        lv_obj_t *label_datetime;
        lv_obj_t *label_debug;
    } debug;

    struct {
        lv_obj_t *cont;
        lv_obj_t *btn_welcome;
        lv_obj_t *btn_clock;
        lv_obj_t *btn_map;
        lv_obj_t *btn_system_info;
        lv_obj_t *btn_settings;
    } entries;

    lv_anim_timeline_t *anim_timeline;
};

/** Create all home-screen widgets under root. */
void dialplate_view_create(dialplate_view_t *view, lv_obj_t *root);

/** Start the entry animation. */
void dialplate_view_appear_animation_start(dialplate_view_t *view);

/** Destroy widgets owned by this view. */
void dialplate_view_delete(dialplate_view_t *view);
