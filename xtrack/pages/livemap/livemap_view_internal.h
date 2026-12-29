/**
 * @file  livemap_view_internal.h
 * @brief Private widget-builder interface shared inside the livemap view module
 *
 * livemap_view.c owns view state and update logic; livemap_view_widgets.c only
 * constructs LVGL objects into the fields of livemap_view_t.  Keeping widget
 * creation separate stops the view's create path from growing into one large
 * function while the public header (livemap_view.h) stays unchanged.
 */
#pragma once

#include "hal/hal_display.h"
#include "livemap_view.h"

#define LIVEMAP_COLOR_ORANGE lv_color_hex(0xff931e)
#define LIVEMAP_COLOR_INFO   lv_color_hex(0x999999)

/* Builders set widget pointers only; event callbacks are attached by the view. */
void livemap_view_widgets_create_map(livemap_view_t *view, lv_obj_t *root);

void livemap_view_widgets_create_loading(livemap_view_t *view, lv_obj_t *root,
                                         const hal_display_info_t *display);

void livemap_view_widgets_create_hud(livemap_view_t *view, lv_obj_t *root,
                                     const hal_display_info_t *display);

void livemap_view_widgets_create_zoom(livemap_view_t *view, lv_obj_t *root,
                                      const hal_display_info_t *display);
