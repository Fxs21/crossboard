/**
 * @file  system_infos_view.h
 * @brief SystemInfos View -- focusable card list with icon shrink animation
 */
#pragma once

#include <lvgl.h>

#define SYSTEM_INFOS_ITEM_COUNT 8

typedef struct system_infos_item_t system_infos_item_t;

struct system_infos_item_t {
    lv_obj_t *cont;
    lv_obj_t *icon;
    lv_obj_t *label_info;
    lv_obj_t *label_data;
};

typedef struct system_infos_view_t system_infos_view_t;

struct system_infos_view_t {
    lv_obj_t *root;
    lv_obj_t *viewport;
    system_infos_item_t sport;
    system_infos_item_t gps;
    system_infos_item_t mag;
    system_infos_item_t imu;
    system_infos_item_t rtc;
    system_infos_item_t battery;
    system_infos_item_t storage;
    system_infos_item_t system;
};

void system_infos_view_create(system_infos_view_t *view, lv_obj_t *root);
void system_infos_view_delete(system_infos_view_t *view);

/** Set multi-line data text on an item's value label */
void system_infos_view_set_data(system_infos_item_t *item, const char *data);

/** (Re)build group: remove stale objects, add all items */
void system_infos_view_group_init(system_infos_view_t *view, lv_group_t *g);

/** Remove all items from group (cleanup on disappear) */
void system_infos_view_group_deinit(system_infos_view_t *view, lv_group_t *g);
