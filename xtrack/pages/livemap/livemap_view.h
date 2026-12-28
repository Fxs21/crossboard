#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

#define LIVEMAP_TILE_GRID         3
#define LIVEMAP_TRACK_POINT_LIMIT 512
#define LIVEMAP_LEVEL_MIN         12
#define LIVEMAP_LEVEL_MAX         18
#define LIVEMAP_LEVEL_DEFAULT     16
#define LIVEMAP_ZOOM_DEBOUNCE_MS  220

typedef struct livemap_view_t livemap_view_t;

struct livemap_view_t {
    lv_style_t style_track;

    struct {
        lv_obj_t *cont;
        lv_obj_t *backdrop;
        lv_obj_t *label_info;
        lv_obj_t *label_speed;
        lv_obj_t *label_unit;
        lv_obj_t *label_trip;
        lv_obj_t *label_time;
    } sport_info;

    struct {
        lv_obj_t *cont;
        lv_obj_t *canvas;
        lv_obj_t *tiles[LIVEMAP_TILE_GRID * LIVEMAP_TILE_GRID];
        lv_obj_t *img_arrow;
        lv_obj_t *line_track;
        int32_t tile_origin_x;
        int32_t tile_origin_y;
        bool tile_grid_valid;
        bool wgs84;
        int level;
        double last_latitude;
        double last_longitude;
        bool has_position;
    } map;

    struct {
        lv_obj_t *back_btn;
        lv_obj_t *zoom_cont;
        lv_obj_t *zoom_in_btn;
        lv_obj_t *zoom_in_label;
        lv_obj_t *zoom_out_btn;
        lv_obj_t *zoom_out_label;
        lv_obj_t *zoom_label;
        lv_timer_t *zoom_timer;
        int pending_level;
    } controls;

    double track_latitude[LIVEMAP_TRACK_POINT_LIMIT];
    double track_longitude[LIVEMAP_TRACK_POINT_LIMIT];
    lv_point_precise_t track_points[LIVEMAP_TRACK_POINT_LIMIT];
    int track_count;
    int32_t track_last_pixel_x;
    int32_t track_last_pixel_y;
    bool track_last_pixel_valid;
};

void livemap_view_create(livemap_view_t *view, lv_obj_t *root);
void livemap_view_delete(livemap_view_t *view);
void livemap_view_set_position(livemap_view_t *view, double latitude, double longitude,
                               float course);
void livemap_view_set_loading_visible(livemap_view_t *view, bool visible);
