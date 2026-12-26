#pragma once

#include "dialplate_model.h"
#include "dialplate_view.h"
#include "page_manager/page.h"

typedef struct page_dialplate_t page_dialplate_t;

struct page_dialplate_t {
    page_t base;
    dialplate_view_t view;
    dialplate_model_t model;
    lv_timer_t *timer;
    lv_obj_t *last_focus;
};

void page_dialplate_init(page_dialplate_t *page);
