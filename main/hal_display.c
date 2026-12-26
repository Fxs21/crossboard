#include "hal_display.h"

#include <string.h>

#include "bsp_board.h"
#include "bsp_display.h"

static uint16_t round_safe_dimension(uint16_t width, uint16_t height)
{
    const uint32_t diameter    = width < height ? width : height;
    uint32_t side              = diameter;
    const uint64_t diameter_sq = (uint64_t)diameter * diameter;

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
    memset(out_info, 0, sizeof(*out_info));

    const bsp_display_desc_t *desc = bsp_display_get_desc();
    if (desc == NULL || !desc->present) {
        return;
    }

    const bsp_board_info_t *board = bsp_board_get_info();
    out_info->width               = desc->width;
    out_info->height              = desc->height;
    out_info->is_round =
        board != NULL && board->id == BSP_BOARD_ID_AURAS3 && desc->width == desc->height ? 1 : 0;

    if (out_info->is_round) {
        out_info->safe_width  = round_safe_dimension(desc->width, desc->height);
        out_info->safe_height = out_info->safe_width;
    } else {
        out_info->safe_width  = desc->width;
        out_info->safe_height = desc->height;
    }
}
