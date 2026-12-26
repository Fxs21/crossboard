#pragma once

#include <lvgl.h>
#include <stdbool.h>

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
        lv_obj_t *img_arrow;
        lv_obj_t *line_track;
    } map;

    bool track_ref_valid;
    double track_ref_latitude;
    double track_ref_longitude;
    lv_point_precise_t track_points[512];
    int track_count;
};

void livemap_view_create(livemap_view_t *view, lv_obj_t *root);
void livemap_view_delete(livemap_view_t *view);
void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course);
void livemap_view_set_loading_visible(livemap_view_t *view, bool visible);
