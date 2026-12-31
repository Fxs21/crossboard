/**
 * @file  startup_view.h
 * @brief Startup View -- Welcome boot animation canvas
 */
#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

#include "welcome_anim.h"

typedef struct {
    lv_obj_t *image;          /**< Centered image widget showing decoded frames */
    lv_image_dsc_t image_dsc; /**< Descriptor over frame_pixels */
    uint8_t *frame_pixels;    /**< RGB565 canvas reused for every frame */
    size_t frame_bytes;       /**< Size of frame_pixels */
    size_t pixel_count;       /**< Welcome animation width * height */
    welcome_anim_t *anim;     /**< Decoder state */
    uint32_t next_delay_ms;   /**< Delay before the next frame is decoded */
    bool has_visible_content; /**< True once a non-black frame was shown */
} startup_view_t;

/**
 * @brief  Create the Welcome animation widgets and draw the first frame
 * @param  view: view state owned by the startup page
 * @param  root: startup page root object
 * @retval true when animation resources and widgets are ready; false falls back to a short splash
 */
bool startup_view_create(startup_view_t *view, lv_obj_t *root);

/**
 * @brief  Decode and display the next animation frame
 * @param  view: view created by startup_view_create
 * @param  out_finished: true after the erase completes or decoding stops
 * @param  out_delay_ms: delay for the following frame when not finished
 * @retval false when the decoder stopped unexpectedly or resources are missing
 */
bool startup_view_next_frame(startup_view_t *view, bool *out_finished, uint32_t *out_delay_ms);

/**
 * @brief  Destroy the animation widgets and release all decoder buffers
 * @param  view: view state owned by the startup page
 */
void startup_view_delete(startup_view_t *view);