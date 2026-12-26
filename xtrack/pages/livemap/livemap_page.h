#pragma once

#include "livemap_model.h"
#include "livemap_view.h"
#include "page_manager/page.h"

typedef struct page_livemap_t page_livemap_t;

struct page_livemap_t {
    page_t base;
    livemap_view_t view;
    livemap_model_t model;
    lv_timer_t *timer;
};

void page_livemap_init(page_livemap_t *page);
