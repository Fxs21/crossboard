/**
 * @file  system_infos_view.h
 * @brief SystemInfos view -- rotating outer icon ring with a centre detail panel
 *
 * The page is one screen: eight icon buttons sit on a ring near the outer
 * bezel. The selected item always rotates to the top (12 o'clock) slot, grows
 * and turns orange; the other seven stay upright, shrink and dim. The centre
 * panel shows only the selected subsystem.
 *
 *   tap an icon            -> select that subsystem
 *   swipe left / right     -> next / previous subsystem (wraps)
 *   swipe up               -> return to Dialplate (left to the presenter)
 *
 * The view only renders data supplied by the presenter; the presenter owns the
 * model polling and decides which subsystem is active.
 */
#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYSTEM_INFOS_PAGE_COUNT     8
#define SYSTEM_INFOS_ROW_COUNT      6
#define SYSTEM_INFOS_TEXT_MAX       40
#define SYSTEM_INFOS_SWITCH_ANIM_MS 160
#define SYSTEM_INFOS_RING_ANIM_MS   240

/** Icon ring slot geometry, authored for the 466 px round and 480x320 rect. */
#define SYSTEM_INFOS_RING_R_ROUND      188
#define SYSTEM_INFOS_RING_R_RECT       140
#define SYSTEM_INFOS_RING_ACTIVE_ROUND 52
#define SYSTEM_INFOS_RING_ACTIVE_RECT  40
#define SYSTEM_INFOS_RING_IDLE_ROUND   38
#define SYSTEM_INFOS_RING_IDLE_RECT    32
#define SYSTEM_INFOS_RING_HOT_MIN      44

/** Carousel order; icon ring order and swipe order both follow this list. */
typedef enum {
    SYSTEM_INFOS_PAGE_BATTERY = 0,
    SYSTEM_INFOS_PAGE_RTC,
    SYSTEM_INFOS_PAGE_STORAGE,
    SYSTEM_INFOS_PAGE_SYSTEM,
    SYSTEM_INFOS_PAGE_GPS,
    SYSTEM_INFOS_PAGE_MAG,
    SYSTEM_INFOS_PAGE_IMU,
    SYSTEM_INFOS_PAGE_SPORT,
} system_infos_page_id_t;

typedef enum {
    SYSTEM_INFOS_HERO_RING = 0,
    SYSTEM_INFOS_HERO_CLOCK,
    SYSTEM_INFOS_HERO_NUMBER,
    SYSTEM_INFOS_HERO_TEXT,
    SYSTEM_INFOS_HERO_COMPASS,
    SYSTEM_INFOS_HERO_ATTITUDE,
} system_infos_hero_kind_t;

typedef enum {
    SYSTEM_INFOS_GESTURE_NEXT = 0,
    SYSTEM_INFOS_GESTURE_PREV,
    SYSTEM_INFOS_GESTURE_BACK,
} system_infos_gesture_t;

typedef void (*system_infos_gesture_cb_t)(void *user_ctx, system_infos_gesture_t gesture);
typedef void (*system_infos_icon_cb_t)(void *user_ctx, int index);

/** Everything the centre panel needs to draw. Zero-initialised = "no data". */
typedef struct {
    const char *title;
    system_infos_hero_kind_t hero_kind;
    /** Ring pages: 0..100 when ring_valid, otherwise the ring stays empty. */
    bool ring_valid;
    int32_t ring_value;
    /** Large numeric hero: digits + '.' only for the round numeric fonts. */
    char hero_value[48];
    char hero_unit[24];
    char hero_caption[48];
    /** Clock pages: formatted time/date and the seconds for the progress bar. */
    int32_t clock_second;
    char clock_time[16];
    char clock_date[48];
    /** Compass: heading in degrees; true when the magnetometer is valid. */
    float compass_deg;
    bool compass_valid;
    /** Attitude: acceleration vector (m/s^2); true when IMU data is valid. */
    float att_x;
    float att_y;
    float att_z;
    bool attitude_valid;
    /** Supporting rows below the hero. An empty label hides the row. */
    const char *labels[SYSTEM_INFOS_ROW_COUNT];
    char values[SYSTEM_INFOS_ROW_COUNT][SYSTEM_INFOS_TEXT_MAX];
} system_infos_page_data_t;

typedef struct system_infos_view_t system_infos_view_t;

typedef struct system_infos_switch_anim_t {
    bool active; /**< the newly built centre panel is fading in */
    uint32_t start_tick;
} system_infos_switch_anim_t;

struct system_infos_view_t {
    lv_obj_t *root;
    lv_obj_t *stage;
    lv_obj_t *page_layer;
    lv_obj_t *gesture;
    /** Eight outer icon buttons, indexed by system_infos_page_id_t. */
    lv_obj_t *buttons[SYSTEM_INFOS_PAGE_COUNT];
    lv_obj_t *button_icons[SYSTEM_INFOS_PAGE_COUNT];
    lv_obj_t *button_labels[SYSTEM_INFOS_PAGE_COUNT];
    uint16_t button_icon_w[SYSTEM_INFOS_PAGE_COUNT];
    uint16_t button_icon_h[SYSTEM_INFOS_PAGE_COUNT];

    system_infos_gesture_cb_t on_gesture;
    system_infos_icon_cb_t on_icon;
    void *user_ctx;

    int page;
    bool content_present; /**< page_layer currently holds a real page (not empty scaffold) */
    bool round;
    int32_t stage_size;
    float scale;
    system_infos_hero_kind_t hero_kind;
    /** Ring gauge animation state (displayed percentage chases target). */
    bool ring_valid;
    int32_t ring_target;
    float ring_display;

    struct {
        bool press_valid;
        lv_point_t press_point;
        lv_point_t last_point;
        uint32_t press_tick;
        uint32_t last_move_tick;
    } gesture_state;

    /** Centre-panel fade-in driven by the 20 ms frame tick. */
    system_infos_switch_anim_t switch_anim;

    /**
     * Ring rotation: the visual angle (degrees, 0 = top, clockwise positive)
     * eases from ring_angle_from to ring_angle_to over 240 ms.
     */
    struct {
        float angle_from;
        float angle_to;
        float angle;
        uint32_t start_tick;
        bool animating;
        int from_index;
        int to_index;
    } ring_anim;
    int ring_page; /**< index currently parked at the top slot */

    struct {
        lv_obj_t *hero_arc;
        lv_obj_t *hero_value;
        lv_obj_t *hero_unit;
        lv_obj_t *hero_caption;
        lv_obj_t *compass_arrow;
        lv_obj_t *att_bubble;
        lv_obj_t *row_value[SYSTEM_INFOS_ROW_COUNT];
    } active;
};

void system_infos_view_create(system_infos_view_t *view, lv_obj_t *root,
                              system_infos_gesture_cb_t on_gesture, system_infos_icon_cb_t on_icon,
                              void *user_ctx);
void system_infos_view_delete(system_infos_view_t *view);
/** Select the active subsystem: updates the ring highlight and centre panel. */
int system_infos_view_set_page(system_infos_view_t *view, int index,
                               const system_infos_page_data_t *data);
void system_infos_view_update(system_infos_view_t *view, const system_infos_page_data_t *data);
/** Advance gauge animation; call every frame while the page is visible. */
void system_infos_view_tick(system_infos_view_t *view, uint32_t now_ms);
/** True while the ring rotation or centre cross-fade is still running. */
bool system_infos_view_is_animating(const system_infos_view_t *view);

#ifdef __cplusplus
}
#endif
