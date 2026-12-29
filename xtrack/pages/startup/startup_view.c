/**
 * @file startup_view.c
 * @brief Startup view -- splash with orange border and entry animation
 */
#include "startup_view.h"

#include <stdbool.h>
#include <stddef.h>

#include "hal/hal_display.h"
#include "resource_pool.h"

#define COLOR_ORANGE        lv_color_hex(0xff931e)
#define LOGO_FONT_ROUND     "agencyb_50"
#define LOGO_FONT_RECT      "agencyb_36"
#define LOGO_WIDTH_ROUND    176
#define LOGO_WIDTH_RECT     110
#define LOGO_HEIGHT         50
#define LOGO_BORDER_WIDTH   3
#define LOGO_ANIM_MS        500
#define LOGO_LABEL_START_Y  50
#define LOGO_LABEL_DELAY_MS 500

static void anim_set_width(void *var, int32_t value)
{
    lv_obj_set_width((lv_obj_t *)var, value);
}

static void anim_set_y(void *var, int32_t value)
{
    lv_obj_set_y((lv_obj_t *)var, value);
}

static void container_create(startup_view_t *view, lv_obj_t *root,
                             const hal_display_info_t *display)
{
    const bool round         = display->is_round != 0;
    const int32_t logo_width = round ? LOGO_WIDTH_ROUND : LOGO_WIDTH_RECT;

    view->cont = lv_obj_create(root);
    lv_obj_remove_style_all(view->cont);
    lv_obj_clear_flag(view->cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(view->cont, logo_width, LOGO_HEIGHT);
    lv_obj_set_style_border_color(view->cont, COLOR_ORANGE, 0);
    lv_obj_set_style_border_side(view->cont, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(view->cont, LOGO_BORDER_WIDTH, 0);
    lv_obj_set_style_border_post(view->cont, true, 0);
    lv_obj_center(view->cont);

    view->label_logo = lv_label_create(view->cont);
    lv_label_set_text(view->label_logo, "X-TRACK");
    lv_obj_set_style_text_font(view->label_logo,
                               resource_pool_get_font(round ? LOGO_FONT_ROUND : LOGO_FONT_RECT), 0);
    lv_obj_set_style_text_color(view->label_logo, lv_color_white(), 0);
    lv_obj_center(view->label_logo);
}

/* Build the two-step timeline: the border grows first, then the label rises
 * into place.  Label geometry is sampled before the first animation touches
 * it, because the timeline animates the label's y from LOGO_LABEL_START_Y. */
static void timeline_create(startup_view_t *view)
{
    /* Layout must run before sampling geometry: lv_obj_get_width()/get_y()
     * return stale zero coordinates for freshly created objects and a
     * 0 -> 0 width animation would leave the splash invisible. */
    lv_obj_update_layout(view->cont);
    const int32_t logo_width = lv_obj_get_width(view->cont);
    const lv_coord_t label_y = lv_obj_get_y(view->label_logo);

    lv_obj_set_y(view->label_logo, LOGO_LABEL_START_Y);
    view->anim_timeline = lv_anim_timeline_create();
    if (view->anim_timeline == NULL) {
        return;
    }

    lv_anim_t container_anim;
    lv_anim_init(&container_anim);
    lv_anim_set_var(&container_anim, view->cont);
    lv_anim_set_exec_cb(&container_anim, anim_set_width);
    lv_anim_set_values(&container_anim, 0, logo_width);
    lv_anim_set_time(&container_anim, LOGO_ANIM_MS);
    lv_anim_set_path_cb(&container_anim, lv_anim_path_ease_out);
    lv_anim_timeline_add(view->anim_timeline, 0, &container_anim);

    lv_anim_t label_anim;
    lv_anim_init(&label_anim);
    lv_anim_set_var(&label_anim, view->label_logo);
    lv_anim_set_exec_cb(&label_anim, anim_set_y);
    lv_anim_set_values(&label_anim, LOGO_LABEL_START_Y, label_y);
    lv_anim_set_time(&label_anim, LOGO_ANIM_MS);
    lv_anim_set_path_cb(&label_anim, lv_anim_path_ease_out);
    lv_anim_timeline_add(view->anim_timeline, LOGO_LABEL_DELAY_MS, &label_anim);
}

void startup_view_create(startup_view_t *view, lv_obj_t *root)
{
    hal_display_info_t display;
    hal_display_get_info(&display);
    container_create(view, root, &display);
    timeline_create(view);
}

void startup_view_delete(startup_view_t *view)
{
    if (view->anim_timeline != NULL) {
        lv_anim_timeline_delete(view->anim_timeline);
        view->anim_timeline = NULL;
    }

    lv_obj_delete(view->label_logo);
    lv_obj_delete(view->cont);
    view->label_logo = NULL;
    view->cont       = NULL;
}
