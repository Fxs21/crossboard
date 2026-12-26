#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Override the simulator GPS clock for deterministic replays
 * @param  elapsed_ms: Simulated milliseconds since startup
 * @note   Without this call the simulator uses the monotonic system clock.
 *         Intended for the headless replay mode in sim/main.c.
 */
void sim_gps_set_elapsed_ms(uint32_t elapsed_ms);

#ifdef __cplusplus
}
#endif
