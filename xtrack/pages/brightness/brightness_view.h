/**
 * @file  brightness_view.h
 * @brief Brightness setting view -- horizontal slider only
 */
#pragma once

#include <lvgl.h>

typedef struct brightness_view_t brightness_view_t;

struct brightness_view_t {
    lv_obj_t *root;
    lv_obj_t *icon;
    lv_obj_t *label_title;
    lv_obj_t *label_percent;
    lv_obj_t *slider;
};

/** Create widgets under root. */
void brightness_view_create(brightness_view_t *view, lv_obj_t *root);

/** Destroy widgets owned by this view. */
void brightness_view_delete(brightness_view_t *view);

/** Show a percentage without firing the change callbacks. */
void brightness_view_set_percent(brightness_view_t *view, uint8_t percent);
