/**
 * @file  dp_track.h
 * @brief DataProc node -- GPS track recording
 */
#pragma once

#include "track_store.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Get the application-wide track store
 * @retval Pointer to the track store maintained by the Track DataProc node
 */
const track_store_t *dp_track_get_store(void);

/**
 * @brief  Clear the application-wide track store
 * @retval None
 */
void dp_track_reset(void);

#ifdef __cplusplus
}
#endif
