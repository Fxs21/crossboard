/**
 * @file  startup_view.c
 * @brief Startup view -- plays the Welcome boot animation on a black background
 */
#include "startup_view.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"

#define TAG "startup"

static bool has_visible_pixel(const uint16_t *pixels, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (pixels[i] != 0u) {
            return true;
        }
    }
    return false;
}

static bool advance_frame(startup_view_t *view, bool *out_finished, uint32_t *out_delay_ms)
{
    uint32_t delay = 0;
    *out_finished  = false;
    if (!welcome_anim_next_frame(view->anim, view->frame_pixels, view->frame_bytes, &delay)) {
        *out_finished = true;
        return false;
    }

    const bool visible = has_visible_pixel((const uint16_t *)view->frame_pixels, view->pixel_count);
    lv_obj_invalidate(view->image);
    if (visible) {
        view->has_visible_content = true;
    } else if (view->has_visible_content) {
        /* The source GIF ends with blank frames after the erase; leave right
         * when the canvas is cleared instead of holding an empty screenshot. */
        *out_finished = true;
        return true;
    }
    *out_delay_ms = delay;
    return true;
}

bool startup_view_create(startup_view_t *view, lv_obj_t *root)
{
    memset(view, 0, sizeof(*view));

    view->anim = welcome_anim_create();
    if (view->anim == NULL) {
        LOG_W(TAG, "Welcome animation unavailable, using fallback splash delay");
        return false;
    }
    view->pixel_count  = (size_t)welcome_anim_info.width * welcome_anim_info.height;
    view->frame_bytes  = view->pixel_count * sizeof(uint16_t);
    view->frame_pixels = (uint8_t *)malloc(view->frame_bytes);
    if (view->frame_pixels == NULL) {
        LOG_E(TAG, "cannot allocate Welcome frame buffer (%u bytes)", (unsigned)view->frame_bytes);
        startup_view_delete(view);
        return false;
    }

    memset(&view->image_dsc, 0, sizeof(view->image_dsc));
    view->image_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
    view->image_dsc.header.cf     = LV_COLOR_FORMAT_RGB565;
    view->image_dsc.header.flags  = 0;
    view->image_dsc.header.w      = welcome_anim_info.width;
    view->image_dsc.header.h      = welcome_anim_info.height;
    view->image_dsc.header.stride = welcome_anim_info.width * sizeof(uint16_t);
    view->image_dsc.data_size     = (uint32_t)view->frame_bytes;
    view->image_dsc.data          = view->frame_pixels;

    view->image = lv_image_create(root);
    if (view->image == NULL) {
        LOG_E(TAG, "cannot create Welcome image widget");
        startup_view_delete(view);
        return false;
    }
    lv_obj_remove_flag(view->image, LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_src(view->image, &view->image_dsc);
    lv_obj_center(view->image);

    bool finished = false;
    if (!advance_frame(view, &finished, &view->next_delay_ms)) {
        LOG_E(TAG, "cannot decode first Welcome frame");
        startup_view_delete(view);
        return false;
    }
    return true;
}

bool startup_view_next_frame(startup_view_t *view, bool *out_finished, uint32_t *out_delay_ms)
{
    if (out_finished == NULL || out_delay_ms == NULL) {
        return false;
    }
    *out_finished = true;
    *out_delay_ms = 0;
    if (view == NULL || view->anim == NULL || view->frame_pixels == NULL || view->image == NULL) {
        return false;
    }
    return advance_frame(view, out_finished, out_delay_ms);
}

void startup_view_delete(startup_view_t *view)
{
    if (view == NULL) {
        return;
    }
    if (view->image != NULL) {
        lv_obj_delete(view->image);
        view->image = NULL;
    }
    welcome_anim_delete(view->anim);
    view->anim = NULL;
    free(view->frame_pixels);
    view->frame_pixels = NULL;
    view->frame_bytes  = 0;
    view->pixel_count  = 0;
}