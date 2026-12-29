/**
 * @file  system_infos_view.h
 * @brief SystemInfos view -- focusable card list with icon shrink animation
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

/* Item order matches the card order top-to-bottom. */
typedef enum {
    SYSTEM_INFOS_ITEM_SPORT = 0,
    SYSTEM_INFOS_ITEM_GPS,
    SYSTEM_INFOS_ITEM_MAG,
    SYSTEM_INFOS_ITEM_IMU,
    SYSTEM_INFOS_ITEM_RTC,
    SYSTEM_INFOS_ITEM_BATTERY,
    SYSTEM_INFOS_ITEM_STORAGE,
    SYSTEM_INFOS_ITEM_SYSTEM,
} system_infos_item_id_t;

typedef struct system_infos_view_t system_infos_view_t;

struct system_infos_view_t {
    lv_obj_t *root;
    lv_obj_t *viewport;
    system_infos_item_t items[SYSTEM_INFOS_ITEM_COUNT];
};

/** Create all cards under root. */
void system_infos_view_create(system_infos_view_t *view, lv_obj_t *root);

/** Destroy widgets owned by this view. */
void system_infos_view_delete(system_infos_view_t *view);

/** Set the multi-line data text of one card. */
void system_infos_view_set_data(system_infos_item_t *item, const char *data);

/** Rebuild the focus group: remove stale objects, add all cards. */
void system_infos_view_group_init(system_infos_view_t *view, lv_group_t *g);

/** Remove all cards from the focus group. */
void system_infos_view_group_deinit(system_infos_view_t *view, lv_group_t *g);
