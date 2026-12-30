/**
 * @file  hal_backlight.h
 * @brief HAL abstraction for display brightness control
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Initialise the platform backlight module
 */
void hal_backlight_init(void);

/**
 * @brief  Whether the platform exposes a controllable display brightness
 */
bool hal_backlight_present(void);

/**
 * @brief  Get the current brightness percentage (0..100)
 */
uint8_t hal_backlight_get_percent(void);

/**
 * @brief  Set the display brightness percentage (0..100, clamped)
 * @retval true if the platform accepted the new brightness
 */
bool hal_backlight_set_percent(uint8_t percent);

#ifdef __cplusplus
}
#endif
