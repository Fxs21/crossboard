/**
 * @file  startup_page.h
 * @brief Startup splash page -- Presenter (wires View + Model)
 *
 * Plays the Welcome boot animation, then replaces itself with Dialplate.
 * No cache, no switch animation.
 */
#pragma once

#include "page_manager/page.h"
#include "startup_view.h"
#include "startup_model.h"

typedef struct page_startup_t {
    page_t base;

    lv_timer_t *play_timer;     /**< Repeating frame timer during Welcome playback */
    lv_timer_t *fallback_timer; /**< One-shot timer when Welcome resources are unavailable */
    bool is_replay;             /**< Opened from the home page: pop back instead of replacing */
    startup_view_t view;        /**< Welcome UI widgets and frame decoder */
    startup_model_t model;      /**< Data layer placeholder */
} page_startup_t;

/** Initialise the startup page (Presenter) */
void page_startup_init(page_startup_t *p);