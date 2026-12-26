#include "hal_display.h"

#include <stdlib.h>

#define SIM_DISPLAY_WIDTH_DEFAULT 466
#define SIM_DISPLAY_HEIGHT_DEFAULT 466
#define SIM_DISPLAY_DIMENSION_MAX 2048

static uint16_t get_dimension(const char *name, uint16_t fallback)
{
    const char *text = getenv(name);
    if (text == NULL || text[0] == '\0') {
        return fallback;
    }

    char *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (end == text || *end != '\0' || value == 0 || value > SIM_DISPLAY_DIMENSION_MAX) {
        return fallback;
    }
    return (uint16_t)value;
}

static uint16_t get_round_safe_dimension(uint16_t width, uint16_t height)
{
    const uint32_t diameter = width < height ? width : height;
    uint32_t side = diameter;
    const uint64_t diameter_sq = (uint64_t)diameter * diameter;

    // The inscribed square must satisfy side^2 + side^2 <= diameter^2.
    while (side > 0 && (uint64_t)side * side * 2 > diameter_sq) {
        side--;
    }
    return (uint16_t)side;
}

void hal_display_get_info(hal_display_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }

    const uint16_t width = get_dimension("SIM_WIDTH", SIM_DISPLAY_WIDTH_DEFAULT);
    const uint16_t height = get_dimension("SIM_HEIGHT", SIM_DISPLAY_HEIGHT_DEFAULT);
    const char *round = getenv("SIM_ROUND");

    out_info->width = width;
    out_info->height = height;
    out_info->is_round = (round == NULL || round[0] != '0') && width == height ? 1 : 0;
    if (out_info->is_round) {
        out_info->safe_width = get_round_safe_dimension(width, height);
        out_info->safe_height = out_info->safe_width;
    } else {
        out_info->safe_width = width;
        out_info->safe_height = height;
    }
}
