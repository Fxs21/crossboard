/**
 * @file  settings_page.h
 * @brief Settings page -- settings hub hosting the brightness control
 *
 * Brightness is no longer a home-screen entry: the Dialplate bottom-centre
 * gear opens this page, and the brightness slider lives inside it. The page
 * keeps the existing brightness HAL wiring and full-screen slider hit area.
 */
#pragma once

#include "brightness_view.h"
#include "page_manager/page.h"

typedef struct page_settings_t page_settings_t;

struct page_settings_t {
    page_t base;
    brightness_view_t view;
    uint8_t percent;
};

void page_settings_init(page_settings_t *page);
