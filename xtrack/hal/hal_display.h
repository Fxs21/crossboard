/**
 * @file  hal_display.h
 * @brief HAL abstraction for display geometry
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Display geometry and visible shape
 *
 * width and height describe the panel. safe_width and safe_height describe
 * the largest axis-aligned area that can display content without being
 * clipped by the visible shape; they equal width and height on a rectangular
 * panel and describe the inscribed square on a circular panel.
 */
typedef struct {
    uint16_t width;       /**< Display width in pixels */
    uint16_t height;      /**< Display height in pixels */
    uint16_t safe_width;  /**< Safe content width in pixels */
    uint16_t safe_height; /**< Safe content height in pixels */
    uint8_t is_round;     /**< Non-zero for a circular visible area */
} hal_display_info_t;

/**
 * @brief  Get display geometry and visible shape
 * @param  out_info: Output structure filled with display geometry
 * @retval None
 */
void hal_display_get_info(hal_display_info_t *out_info);

#ifdef __cplusplus
}
#endif
