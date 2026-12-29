/**
 * @file main.c
 * @brief LVGL SDL2 simulator entry point
 *
 * Display geometry and shape come from hal_display_get_info(). The simulator
 * defaults to AuraS3 (466x466 round). Set SIM_WIDTH, SIM_HEIGHT and SIM_ROUND=0
 * for a rectangular panel such as the upstream 480x320 layout.
 *
 * SIM_SHOT=/tmp/frame.ppm and SIM_SHOT_DELAY=<ms> export the visible frame and
 * a round-screen content report, then exit. SIM_PERF=1 shows the LVGL
 * performance and memory monitors.
 *
 * SIM_REPLAY_OUT=<csv> enables the headless replay mode: no SDL window, a
 * virtual LVGL clock and the full App running against the GPS replay file in
 * SIM_GPS_FILE. SIM_REPLAY_MS=<ms> sets the replay duration and
 * SIM_REPLAY_UI_OUT=<txt> dumps the active screen's label texts at the end.
 */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif

#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app.h"
#include "data_proc/sport_status.h"
#include "hal/hal.h"
#include "hal/hal_display.h"
#include "hal/hal_gps_sim.h"
#include "hal/hal_sdl.h"
#include "log.h"
#include "lvgl.h"

#define TAG "main"

#define REPLAY_START_TICK_MS 1000u
#define REPLAY_STEP_MS       10u
#define REPLAY_DEFAULT_MS    12000u
#define SIM_SHOT_DEFAULT_DELAY_MS 6000u

typedef struct {
    hal_display_info_t info;
    uint8_t *bezel_buffer;
    lv_image_dsc_t bezel_dsc;
} sim_bezel_t;

typedef struct {
    unsigned int count;
    unsigned int clipped;
} clip_report_t;

static sim_bezel_t s_bezel;

static uint32_t s_render_count;
static uint32_t s_render_last_ms;
static uint32_t s_render_start_ms;
static uint32_t s_render_max_gap_ms;
static uint32_t s_render_max_time_ms;
static uint32_t s_render_report_ms;

static uint32_t s_virtual_tick_ms;
static uint8_t *s_headless_buffer;
static FILE *s_replay_status_file;
static uint32_t s_replay_start_tick;

static bool env_is_set(const char *name)
{
    const char *value = getenv(name);
    return value != NULL && value[0] != '\0' && value[0] != '0';
}

static bool point_outside_circle(const lv_area_t *area, int32_t radius)
{
    /* LVGL areas are inclusive pixel rectangles; test the outer pixel corners. */
    const int32_t corners[4][2] = {
        {area->x1, area->y1},
        {area->x2, area->y1},
        {area->x1, area->y2},
        {area->x2, area->y2},
    };

    for (size_t i = 0; i < sizeof(corners) / sizeof(corners[0]); i++) {
        const int64_t dx = corners[i][0] - radius;
        const int64_t dy = corners[i][1] - radius;
        if (dx * dx + dy * dy > (int64_t)radius * radius) {
            return true;
        }
    }
    return false;
}

static bool object_is_visible(lv_obj_t *obj)
{
    for (lv_obj_t *item = obj; item != NULL; item = lv_obj_get_parent(item)) {
        if (lv_obj_has_flag(item, LV_OBJ_FLAG_HIDDEN)) {
            return false;
        }
        if (item == lv_screen_active() || item == lv_layer_top() || item == lv_layer_sys() ||
            item == lv_layer_bottom()) {
            break;
        }
    }
    return true;
}

/* Full-screen map layers and backdrops intentionally cover the round bezel
 * corners; pages mark them with LV_OBJ_FLAG_USER_1 so clip checks skip them. */
static bool object_is_background(lv_obj_t *obj)
{
    for (lv_obj_t *item = obj; item != NULL; item = lv_obj_get_parent(item)) {
        if (lv_obj_has_flag(item, LV_OBJ_FLAG_USER_1)) {
            return true;
        }
        if (item == lv_screen_active() || item == lv_layer_top() || item == lv_layer_sys() ||
            item == lv_layer_bottom()) {
            break;
        }
    }
    return false;
}

static lv_area_t get_object_area(lv_obj_t *obj)
{
    lv_area_t area;
    lv_obj_get_coords(obj, &area);

    if (lv_obj_check_type(obj, &lv_line_class)) {
        const lv_point_precise_t *points = lv_line_get_points(obj);
        const uint32_t count             = lv_line_get_point_count(obj);
        if (points != NULL && count > 0) {
            lv_value_precise_t min_x = points[0].x;
            lv_value_precise_t max_x = points[0].x;
            lv_value_precise_t min_y = points[0].y;
            lv_value_precise_t max_y = points[0].y;
            for (uint32_t i = 1; i < count; i++) {
                if (points[i].x < min_x) {
                    min_x = points[i].x;
                }
                if (points[i].x > max_x) {
                    max_x = points[i].x;
                }
                if (points[i].y < min_y) {
                    min_y = points[i].y;
                }
                if (points[i].y > max_y) {
                    max_y = points[i].y;
                }
            }
            area.x1 += (int32_t)min_x;
            area.x2 = area.x1 + (int32_t)(max_x - min_x);
            area.y1 += (int32_t)min_y;
            area.y2 = area.y1 + (int32_t)(max_y - min_y);
        }
    }
    return area;
}

static lv_area_t get_visible_area(lv_obj_t *obj)
{
    lv_area_t area = get_object_area(obj);

    for (lv_obj_t *parent = lv_obj_get_parent(obj); parent != NULL;
         parent           = lv_obj_get_parent(parent)) {
        if (parent == lv_screen_active() || parent == lv_layer_top() || parent == lv_layer_sys() ||
            parent == lv_layer_bottom()) {
            break;
        }
        if (lv_obj_has_flag(parent, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) {
            continue;
        }
        lv_area_t parent_area;
        lv_obj_get_coords(parent, &parent_area);
        if (area.x1 < parent_area.x1) {
            area.x1 = parent_area.x1;
        }
        if (area.y1 < parent_area.y1) {
            area.y1 = parent_area.y1;
        }
        if (area.x2 > parent_area.x2) {
            area.x2 = parent_area.x2;
        }
        if (area.y2 > parent_area.y2) {
            area.y2 = parent_area.y2;
        }
        if (area.x2 <= area.x1 || area.y2 <= area.y1) {
            return area;
        }
    }

    if (area.x1 < 0) {
        area.x1 = 0;
    }
    if (area.y1 < 0) {
        area.y1 = 0;
    }
    if (area.x2 > (int32_t)s_bezel.info.width - 1) {
        area.x2 = (int32_t)s_bezel.info.width - 1;
    }
    if (area.y2 > (int32_t)s_bezel.info.height - 1) {
        area.y2 = (int32_t)s_bezel.info.height - 1;
    }
    return area;
}

static void on_render_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    const uint32_t now         = lv_tick_get();

    if (code == LV_EVENT_RENDER_START) {
        if (s_render_last_ms != 0) {
            const uint32_t gap = now - s_render_last_ms;
            if (gap > s_render_max_gap_ms) {
                s_render_max_gap_ms = gap;
            }
        }
        s_render_last_ms  = now;
        s_render_start_ms = now;
    } else if (code == LV_EVENT_RENDER_READY) {
        const uint32_t elapsed = now - s_render_start_ms;
        if (elapsed > s_render_max_time_ms) {
            s_render_max_time_ms = elapsed;
        }
        s_render_count++;
    }
}

static void report_render_statistics(uint32_t now)
{
    if (now - s_render_report_ms < 1000) {
        return;
    }

    LOG_I(TAG, "render %u frames/s, max gap %u ms, max render %u ms", (unsigned)s_render_count,
          (unsigned)s_render_max_gap_ms, (unsigned)s_render_max_time_ms);
    s_render_count       = 0;
    s_render_max_gap_ms  = 0;
    s_render_max_time_ms = 0;
    s_render_report_ms   = now;
}

static lv_obj_tree_walk_res_t print_clip_cb(lv_obj_t *obj, void *user_data)
{
    clip_report_t *report = user_data;
    const int32_t radius  = s_bezel.info.width / 2;

    if (obj == lv_screen_active() || obj == lv_layer_top() || obj == lv_layer_sys() ||
        obj == lv_layer_bottom()) {
        return LV_OBJ_TREE_WALK_NEXT;
    }
    if (lv_obj_get_child_count(obj) != 0 || !object_is_visible(obj)) {
        return LV_OBJ_TREE_WALK_NEXT;
    }
    if (object_is_background(obj)) {
        return LV_OBJ_TREE_WALK_NEXT;
    }

    lv_area_t area = get_visible_area(obj);
    if (area.x2 <= area.x1 || area.y2 <= area.y1) {
        return LV_OBJ_TREE_WALK_NEXT;
    }

    // Background layers and the simulator bezel intentionally cover the
    // complete panel, including the corners outside the visible circle.
    if (area.x1 <= 0 && area.y1 <= 0 && area.x2 >= (int32_t)s_bezel.info.width - 1 &&
        area.y2 >= (int32_t)s_bezel.info.height - 1) {
        return LV_OBJ_TREE_WALK_NEXT;
    }

    report->count++;
    if (point_outside_circle(&area, radius)) {
        report->clipped++;
        LOG_W(TAG, "CLIP x=%d..%d y=%d..%d", area.x1, area.x2, area.y1, area.y2);
    }
    return LV_OBJ_TREE_WALK_NEXT;
}

static uint32_t replay_tick_get(void)
{
    return s_virtual_tick_ms;
}

static void headless_flush_cb(lv_display_t *display, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;
    (void)px_map;
    lv_display_flush_ready(display);
}

static lv_display_t *headless_display_create(int32_t width, int32_t height)
{
    lv_display_t *display = lv_display_create(width, height);
    if (display == NULL) {
        LOG_E(TAG, "cannot create headless display");
        return NULL;
    }

    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    const uint32_t stride = lv_draw_buf_width_to_stride((uint32_t)width, LV_COLOR_FORMAT_RGB565);
    const size_t size     = (size_t)stride * (size_t)height;
    s_headless_buffer     = malloc(size + LV_DRAW_BUF_ALIGN);
    if (s_headless_buffer == NULL) {
        LOG_E(TAG, "no memory for headless display buffer");
        return NULL;
    }

    uint8_t *buffer = lv_draw_buf_align(s_headless_buffer, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, buffer, NULL, (uint32_t)size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, headless_flush_cb);
    lv_display_set_default(display);
    return display;
}

static int on_replay_sport_status(account_t *account, account_event_param_t *param)
{
    (void)account;

    if (param->event != ACCOUNT_EVENT_PUB_PUBLISH || param->tran == NULL ||
        strcmp(param->tran->id, "SportStatus") != 0 || param->size != sizeof(sport_status_t)) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    const sport_status_t *status = (const sport_status_t *)param->data;
    const uint32_t elapsed_ms    = s_virtual_tick_ms - s_replay_start_tick;
    fprintf(
        s_replay_status_file,
        "%" PRIu32 ",%" PRIu32 ",%.9g,%.9g,%.9g,%.9g,%" PRIu64 ",%.9g,%.9g,%" PRIu64 "\n",
        elapsed_ms, status->last_tick_ms, (double)status->speed_kph, (double)status->max_speed_kph,
        (double)status->avg_speed_kph, (double)status->single_distance_m, status->single_time_ms,
        (double)status->single_calorie, (double)status->total_distance_m, status->total_time_ms);
    return ACCOUNT_OK;
}

static lv_obj_tree_walk_res_t dump_label_cb(lv_obj_t *obj, void *user_data)
{
    FILE *file = user_data;
    if (!lv_obj_check_type(obj, &lv_label_class)) {
        return LV_OBJ_TREE_WALK_NEXT;
    }

    const char *text = lv_label_get_text(obj);
    if (text == NULL) {
        return LV_OBJ_TREE_WALK_NEXT;
    }
    fputs("label=", file);
    for (const char *character = text; *character != '\0'; character++) {
        if (*character == '\n') {
            fputs("\\n", file);
        } else if (*character == '\r') {
            fputs("\\r", file);
        } else if (*character == '\t') {
            fputs("\\t", file);
        } else if ((unsigned char)*character >= 0x20 && (unsigned char)*character < 0x7f) {
            fputc(*character, file);
        } else {
            fputc('?', file);
        }
    }
    fputc('\n', file);
    return LV_OBJ_TREE_WALK_NEXT;
}

static bool write_visible_labels(const char *path)
{
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        LOG_E(TAG, "cannot open %s", path);
        return false;
    }
    lv_obj_tree_walk(lv_screen_active(), dump_label_cb, file);
    fclose(file);
    LOG_I(TAG, "visible label text written: %s", path);
    return true;
}

static void round_bezel_create(void)
{
    const uint32_t width     = s_bezel.info.width;
    const uint32_t height    = s_bezel.info.height;
    const size_t buffer_size = (size_t)width * height * 4;
    const double center_x    = width / 2.0;
    const double center_y    = height / 2.0;
    const double radius      = (double)width / 2.0;
    const double radius_sq   = radius * radius;

    s_bezel.bezel_buffer = calloc(1, buffer_size);
    if (s_bezel.bezel_buffer == NULL) {
        LOG_E(TAG, "no memory for round bezel");
        return;
    }

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint8_t *pixel  = &s_bezel.bezel_buffer[((size_t)y * width + x) * 4];
            const double dx = (x + 0.5) - center_x;
            const double dy = (y + 0.5) - center_y;
            pixel[0]        = 0x00;
            pixel[1]        = 0x00;
            pixel[2]        = 0x00;
            pixel[3]        = dx * dx + dy * dy > radius_sq ? 0xFF : 0x00;
        }
    }

    s_bezel.bezel_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
    s_bezel.bezel_dsc.header.cf     = LV_COLOR_FORMAT_ARGB8888;
    s_bezel.bezel_dsc.header.flags  = 0;
    s_bezel.bezel_dsc.header.w      = width;
    s_bezel.bezel_dsc.header.h      = height;
    s_bezel.bezel_dsc.header.stride = width * 4;
    s_bezel.bezel_dsc.data_size     = buffer_size;
    s_bezel.bezel_dsc.data          = s_bezel.bezel_buffer;
    s_bezel.bezel_dsc.reserved      = NULL;

    lv_obj_t *image = lv_image_create(lv_layer_top());
    lv_image_set_src(image, &s_bezel.bezel_dsc);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(image, 0, 0);
}

static bool write_ppm(const char *path)
{
    lv_draw_buf_t *snapshots[3] = {NULL, NULL, NULL};
    lv_obj_t *layers[3]         = {
        lv_screen_active(),
        lv_layer_top(),
        lv_layer_sys(),
    };
    bool ok = false;

    for (size_t i = 0; i < 3; i++) {
        snapshots[i] = lv_snapshot_take(layers[i], LV_COLOR_FORMAT_ARGB8888);
        if (snapshots[i] == NULL) {
            LOG_E(TAG, "LVGL layer %zu snapshot failed", i);
            goto done;
        }
    }

    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        LOG_E(TAG, "cannot open %s", path);
        goto done;
    }

    const uint32_t width  = s_bezel.info.width;
    const uint32_t height = s_bezel.info.height;
    const double center_x = width / 2.0;
    const double center_y = height / 2.0;
    const double radius   = (double)width / 2.0;
    fprintf(file, "P6\n%u %u\n255\n", (unsigned)width, (unsigned)height);

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t r = 0;
            uint32_t g = 0;
            uint32_t b = 0;

            for (size_t i = 0; i < 3; i++) {
                lv_draw_buf_t *snapshot = snapshots[i];
                if (snapshot == NULL || (int32_t)x >= snapshot->header.w ||
                    (int32_t)y >= snapshot->header.h) {
                    continue;
                }
                const uint8_t *pixel =
                    snapshot->data + (size_t)y * snapshot->header.stride + (size_t)x * 4;
                const uint32_t alpha = pixel[3];
                r                    = (pixel[2] * alpha + r * (255 - alpha)) / 255;
                g                    = (pixel[1] * alpha + g * (255 - alpha)) / 255;
                b                    = (pixel[0] * alpha + b * (255 - alpha)) / 255;
            }

            if (s_bezel.info.is_round) {
                const double dx = (x + 0.5) - center_x;
                const double dy = (y + 0.5) - center_y;
                if (dx * dx + dy * dy > radius * radius) {
                    r = g = b = 0;
                }
            }

            const uint8_t rgb[3] = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
            if (fwrite(rgb, 1, sizeof(rgb), file) != sizeof(rgb)) {
                LOG_E(TAG, "short write to %s", path);
                (void)fclose(file);
                goto done;
            }
        }
    }

    if (fclose(file) != 0) {
        LOG_E(TAG, "cannot close %s", path);
        goto done;
    }
    LOG_I(TAG, "screenshot written: %s", path);
    ok = true;

done:
    for (size_t i = 0; i < 3; i++) {
        if (snapshots[i] != NULL) {
            lv_draw_buf_destroy(snapshots[i]);
        }
    }
    return ok;
}

static uint32_t get_env_u32(const char *name, uint32_t fallback)
{
    const char *text = getenv(name);
    if (text == NULL || text[0] == '\0') {
        return fallback;
    }

    if (text[0] == '-') {
        return fallback;
    }
    char *end           = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (end == text || *end != '\0') {
        return fallback;
    }
    return (uint32_t)value;
}

static int run_replay(const char *status_path, uint32_t duration_ms)
{
    if (getenv("SIM_GPS_FILE") == NULL || getenv("SIM_GPS_FILE")[0] == '\0') {
        LOG_E(TAG, "replay mode needs SIM_GPS_FILE");
        return 1;
    }

    s_virtual_tick_ms   = REPLAY_START_TICK_MS;
    s_replay_start_tick = s_virtual_tick_ms;
    lv_tick_set_cb(replay_tick_get);

    hal_init();
    hal_display_get_info(&s_bezel.info);

    lv_display_t *display =
        headless_display_create((int32_t)s_bezel.info.width, (int32_t)s_bezel.info.height);
    if (display == NULL) {
        return 1;
    }
    lv_sysmon_hide_performance(display);
    lv_sysmon_hide_memory(display);
    lv_display_delete_refr_timer(display);

    if (!app_init()) {
        return 1;
    }

    s_replay_status_file = fopen(status_path, "w");
    if (s_replay_status_file == NULL) {
        LOG_E(TAG, "cannot open %s", status_path);
        return 1;
    }
    fputs("elapsed_ms,last_tick_ms,speed_kph,max_speed_kph,avg_speed_kph,"
          "single_distance_m,single_time_ms,single_calorie,total_distance_m,total_time_ms\n",
          s_replay_status_file);

    account_t *logger = account_create(g_data_center, "ReplayLog", 0, NULL);
    if (logger == NULL || !account_subscribe(logger, "SportStatus")) {
        LOG_E(TAG, "cannot subscribe replay logger to SportStatus");
        fclose(s_replay_status_file);
        s_replay_status_file = NULL;
        return 1;
    }
    account_set_callback(logger, on_replay_sport_status);

    while (s_virtual_tick_ms - s_replay_start_tick <= duration_ms) {
        sim_gps_set_elapsed_ms(s_virtual_tick_ms - s_replay_start_tick);
        (void)lv_timer_handler();
        s_virtual_tick_ms += REPLAY_STEP_MS;
    }

    bool ok = true;
    const char *ui_path = getenv("SIM_REPLAY_UI_OUT");
    if (ui_path != NULL && ui_path[0] != '\0' && !write_visible_labels(ui_path)) {
        ok = false;
    }
    fclose(s_replay_status_file);
    s_replay_status_file = NULL;
    free(s_headless_buffer);
    s_headless_buffer = NULL;

    LOG_I(TAG, "replay done: %" PRIu32 " ms, output %s", duration_ms, status_path);
    return ok ? 0 : 1;
}

int main(void)
{
    lv_init();

    const char *replay_path = getenv("SIM_REPLAY_OUT");
    if (replay_path != NULL && replay_path[0] != '\0') {
        uint32_t replay_ms = get_env_u32("SIM_REPLAY_MS", REPLAY_DEFAULT_MS);
        return run_replay(replay_path, replay_ms);
    }

    hal_init();
    hal_display_get_info(&s_bezel.info);

    lv_display_t *display =
        hal_init_display((int32_t)s_bezel.info.width, (int32_t)s_bezel.info.height);
    lv_sysmon_hide_performance(display);
    lv_sysmon_hide_memory(display);
    if (env_is_set("SIM_PERF")) {
        lv_sysmon_show_performance(display);
        lv_sysmon_show_memory(display);
    }

    if (!app_init()) {
        return 1;
    }
    if (s_bezel.info.is_round) {
        round_bezel_create();
    }
    if (env_is_set("SIM_FPS")) {
        lv_display_add_event_cb(display, on_render_event, LV_EVENT_RENDER_START, NULL);
        lv_display_add_event_cb(display, on_render_event, LV_EVENT_RENDER_READY, NULL);
        s_render_report_ms = lv_tick_get();
    }

    const char *shot_path = getenv("SIM_SHOT");
    const uint32_t shot_delay = get_env_u32("SIM_SHOT_DELAY", SIM_SHOT_DEFAULT_DELAY_MS);

    LOG_I(TAG, "LVGL simulator started (%ux%u, %s)", (unsigned)s_bezel.info.width,
          (unsigned)s_bezel.info.height, s_bezel.info.is_round ? "round" : "rect");

    int exit_code = 0;
    while (true) {
        uint32_t delay = lv_timer_handler();
        if (delay == LV_NO_TIMER_READY) {
            delay = LV_DEF_REFR_PERIOD;
        }

        if (env_is_set("SIM_FPS")) {
            report_render_statistics(lv_tick_get());
        }
        if (shot_path != NULL && lv_tick_get() >= shot_delay) {
            clip_report_t report = {0};
            if (s_bezel.info.is_round) {
                LOG_I(TAG, "round content report (radius %u)", (unsigned)(s_bezel.info.width / 2));
                lv_obj_tree_walk(lv_screen_active(), print_clip_cb, &report);
                lv_obj_tree_walk(lv_layer_top(), print_clip_cb, &report);
                LOG_I(TAG, "leaf objects checked=%u clipped=%u", (unsigned)report.count,
                      (unsigned)report.clipped);
            }
            if (!write_ppm(shot_path)) {
                exit_code = 1;
            }
            if (s_bezel.info.is_round && report.clipped != 0) {
                exit_code = 1;
            }
            break;
        }
        usleep(delay * 1000);
    }

    free(s_bezel.bezel_buffer);
    return exit_code;
}
