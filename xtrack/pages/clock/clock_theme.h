/**
 * @file  clock_theme.h
 * @brief Clock face theme interface
 *
 * Each theme creates its widget tree under parent and returns the theme root.
 * update() receives a broken-down local time and tick() advances per-frame
 * animations. Widgets and draw buffers are owned by the LVGL tree, so deleting
 * the theme root releases them.
 */
#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct clock_theme_t {
    const char *name;
    lv_obj_t *(*create)(lv_obj_t *parent);
    bool (*update)(const struct tm *tm);
    bool (*tick)(uint32_t now_ms);
} clock_theme_t;

static inline bool clock_theme_set_label_text(lv_obj_t *label, const char *text)
{
    if (label == NULL || text == NULL) {
        return false;
    }
    const char *current = lv_label_get_text(label);
    if (current != NULL && strcmp(current, text) == 0) {
        return false;
    }
    lv_label_set_text(label, text);
    return true;
}

#ifdef __cplusplus
}
#endif
