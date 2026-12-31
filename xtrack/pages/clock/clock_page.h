/**
 * @file  clock_page.h
 * @brief Clock page -- Presenter (wires View + Model)
 */
#pragma once

#include "clock_view.h"
#include "data_center/data_center.h"
#include "hal/hal_clock.h"
#include "page_manager/page.h"

typedef struct page_clock_t page_clock_t;

struct page_clock_t {
    page_t base;

    clock_view_t view;
    struct {
        account_t *account;
        hal_clock_info_t clock;
    } model;

    lv_timer_t *timer;
    uint32_t last_pull_tick;
};

void page_clock_init(page_clock_t *page);
