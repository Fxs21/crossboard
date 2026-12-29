#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "data_proc/track_simplifier.h"
#include "utils/map_frame.h"

#define LIVEMAP_LEVEL_MIN        12
#define LIVEMAP_LEVEL_MAX        18
#define LIVEMAP_LEVEL_DEFAULT    17
#define LIVEMAP_ZOOM_DEBOUNCE_MS 220

typedef struct livemap_view_t livemap_view_t;

struct livemap_view_t {
    lv_style_t style_track;

    struct {
        lv_obj_t *cont;
        lv_obj_t *label_info;
        lv_obj_t *label_speed;
        lv_obj_t *label_unit;
        lv_obj_t *label_trip;
        lv_obj_t *label_time;
    } sport_info;

    struct {
        lv_obj_t *cont;
        lv_obj_t *canvas;    /**< container holding the frame image and the track line */
        lv_obj_t *frame_img; /**< lv_image drawing the decoded frame canvas */
        lv_obj_t *img_arrow;
        lv_obj_t *line_track;
        lv_obj_t *spinner; /**< loading animation while the worker builds a frame */
        lv_timer_t *poll_timer;
        map_frame_loader_t *loader;
        map_frame_t frame;        /**< displayed frame; pixels are owned by the loader */
        lv_image_dsc_t frame_dsc; /**< descriptor handed to LVGL for the displayed canvas */
        bool frame_valid;
        int32_t pixel_x; /**< last computed GPS map pixel at the target level */
        int32_t pixel_y;
        bool have_pixel;
        /* View anchor: the map pixel shown at screen centre. Pinned until the
         * GPS marker leaves the follow deadzone, then moved to the marker. */
        int32_t anchor_x;
        int32_t anchor_y;
        double anchor_latitude;
        double anchor_longitude;
        bool anchor_valid;
        int cols;
        int rows;
        int32_t canvas_w;
        int32_t canvas_h;
        bool wgs84;
        int level; /**< target zoom level from the user */
        double last_latitude;
        double last_longitude;
        bool has_position;
        /* Last request handed to the loader (dedupes repeated GPS ticks). */
        int req_level;
        int32_t req_origin_x;
        int32_t req_origin_y;
        bool req_pending;
        bool req_valid;
    } map;

    struct {
        lv_obj_t *home_btn;
        lv_obj_t *zoom_cont;
        lv_obj_t *zoom_in_btn;
        lv_obj_t *zoom_in_label;
        lv_obj_t *zoom_out_btn;
        lv_obj_t *zoom_out_label;
        lv_obj_t *zoom_label;
        lv_obj_t *level_box;
        lv_timer_t *zoom_timer;
        int pending_level;
    } controls;

    track_point_t *track_simplified;
    size_t track_simplified_capacity;
    lv_point_precise_t *track_points;
    size_t track_point_count;
    size_t track_point_capacity;
    uint32_t track_version;
    int track_level;
    int32_t track_origin_x;
    int32_t track_origin_y;
    bool track_cache_valid;
};

void livemap_view_create(livemap_view_t *view, lv_obj_t *root);
void livemap_view_delete(livemap_view_t *view);
void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course);
void livemap_view_set_loading_visible(livemap_view_t *view, bool visible);
