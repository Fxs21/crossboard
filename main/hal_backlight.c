#include "hal_backlight.h"

#include <stdbool.h>
#include <stdint.h>

#include "bsp_backlight.h"
#include "bsp_ui.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "hal_backlight_board.h"

#define TAG "hal_backlight"

#define BACKLIGHT_DEFAULT_PERCENT 100
#define BACKLIGHT_MAX_PERCENT     100

static bsp_ui_handle_t s_ui;
static uint8_t s_percent = BACKLIGHT_DEFAULT_PERCENT;

void hal_backlight_bind_ui(void *ui_handle)
{
    s_ui = (bsp_ui_handle_t)ui_handle;
}

void hal_backlight_init(void)
{
    ESP_LOGI(TAG, "backlight HAL ready, present=%d", hal_backlight_present() ? 1 : 0);
}

bool hal_backlight_present(void)
{
    const bsp_backlight_desc_t *desc = bsp_backlight_get_desc();
    return desc != NULL && desc->present;
}

uint8_t hal_backlight_get_percent(void)
{
    return s_percent;
}

bool hal_backlight_set_percent(uint8_t percent)
{
    if (percent > BACKLIGHT_MAX_PERCENT) {
        percent = BACKLIGHT_MAX_PERCENT;
    }
    if (!hal_backlight_present() || s_ui == NULL) {
        return false;
    }
    esp_err_t ret = bsp_ui_set_backlight(s_ui, percent);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "set %u%% failed: %s", (unsigned)percent, esp_err_to_name(ret));
        return false;
    }
    s_percent = percent;
    return true;
}
