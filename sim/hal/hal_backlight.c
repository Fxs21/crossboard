/**
 * @file hal_backlight.c
 * @brief HAL backlight -- brightness state for the PC simulator
 *
 * The PC has no panel brightness control; keep the requested percentage so
 * the brightness page can round-trip its value. SIM_BRIGHTNESS sets the
 * simulated power-on brightness (0..100, default 100).
 */
#include "hal_backlight.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"

#define TAG "hal_backlight"

#define SIM_BRIGHTNESS_DEFAULT 100
#define SIM_BRIGHTNESS_MAX     100

static uint8_t s_percent = SIM_BRIGHTNESS_DEFAULT;

static bool parse_percent(const char *text, uint8_t *out_percent)
{
    if (text == NULL || text[0] == '\0' || text[0] == '-') {
        return false;
    }
    char *end           = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (end == text || *end != '\0' || value > SIM_BRIGHTNESS_MAX) {
        return false;
    }
    *out_percent = (uint8_t)value;
    return true;
}

void hal_backlight_init(void)
{
    const char *text = getenv("SIM_BRIGHTNESS");
    uint8_t percent  = SIM_BRIGHTNESS_DEFAULT;
    if (text != NULL && text[0] != '\0') {
        if (parse_percent(text, &percent)) {
            s_percent = percent;
        } else {
            LOG_W(TAG, "invalid SIM_BRIGHTNESS '%s', using %u%%", text, SIM_BRIGHTNESS_DEFAULT);
        }
    }
    LOG_I(TAG, "simulated brightness %u%%", (unsigned)s_percent);
}

bool hal_backlight_present(void)
{
    return true;
}

uint8_t hal_backlight_get_percent(void)
{
    return s_percent;
}

bool hal_backlight_set_percent(uint8_t percent)
{
    if (percent > SIM_BRIGHTNESS_MAX) {
        percent = SIM_BRIGHTNESS_MAX;
    }
    if (s_percent != percent) {
        s_percent = percent;
        LOG_I(TAG, "brightness %u%%", (unsigned)percent);
    }
    return true;
}
