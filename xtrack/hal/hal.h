/**
 * @file  hal.h
 * @brief Hardware Abstraction Layer -- platform-neutral init entry
 *
 * Module interfaces are declared in the hal_*.h headers in this directory.
 * Each platform provides its own implementation of those modules:
 *   - PC simulator: sim HAL (host time/storage/map tiles, simulated GPS/IMU/MAG/power)
 *   - board port:   main/hal_*.c built on the BSP (offline map is a stub for now)
 *
 * Platform-specific display/input init is NOT here; on the PC simulator it
 * lives in hal_sdl.h, on the board it comes from the BSP.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Initialize all HAL modules (clock, GPS, IMU, power, storage, ...)
 * @note   Call before app_init(). Each module's init may be a no-op when
 *         the corresponding hardware is absent.
 */
void hal_init(void);

#ifdef __cplusplus
}
#endif
