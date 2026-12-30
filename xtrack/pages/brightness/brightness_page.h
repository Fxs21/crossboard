#pragma once

#include "brightness_view.h"
#include "page_manager/page.h"

typedef struct page_brightness_t page_brightness_t;

struct page_brightness_t {
    page_t base;
    brightness_view_t view;
    uint8_t percent;
};

void page_brightness_init(page_brightness_t *page);
