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
    lv_obj_t *last_focus;
};

void page_system_infos_init(page_system_infos_t *page);
