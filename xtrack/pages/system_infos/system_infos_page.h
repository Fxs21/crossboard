/**
 * @file  system_infos_page.h
 * @brief SystemInfos page -- eight-page instrument carousel presenter
 */
#pragma once

#include "page_manager/page.h"
#include "system_infos_model.h"
#include "system_infos_view.h"

typedef struct page_system_infos_t page_system_infos_t;

struct page_system_infos_t {
    page_t base;
    system_infos_view_t view;
    system_infos_model_t model;
    lv_timer_t *timer;

    /** Structured presentation cache for the active page. */
    system_infos_page_data_t data;
    /** Last time the model was pulled (keeps I2C polling at 1 Hz). */
    uint32_t last_pull_tick;
};

void page_system_infos_init(page_system_infos_t *page);
