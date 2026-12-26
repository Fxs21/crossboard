/**
 * @file  gps_filter.h
 * @brief GPS fix validity and satellite status classification
 *
 * This module only decides whether a fix is usable and which status it has.
 * It does not smooth positions or speeds.
 */
#pragma once

#include <stdbool.h>

#include "hal/hal_gps.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GPS_FILTER_STATUS_NO_FIX = 0, /**< Invalid fix or fewer than 3 satellites */
    GPS_FILTER_STATUS_UNSTABLE,   /**< Valid fix with 3 to 7 satellites */
    GPS_FILTER_STATUS_FIXED,      /**< Valid fix with 8 or more satellites */
} gps_filter_status_t;

typedef struct gps_filter_t gps_filter_t;

struct gps_filter_t {
    gps_filter_status_t status; /**< Latest classified status */
    hal_gps_info_t fix;         /**< Latest raw input snapshot */
};

/**
 * @brief  Reset the filter state.
 * @param  filter: Filter instance
 * @retval None
 */
void gps_filter_init(gps_filter_t *filter);

/**
 * @brief  Classify one GPS snapshot without storing it.
 * @param  gps: Raw GPS snapshot
 * @retval NO_FIX for invalid or fewer than 3 satellites, UNSTABLE for 3 to 7,
 *         FIXED for 8 or more
 */
gps_filter_status_t gps_filter_classify(const hal_gps_info_t *gps);

/**
 * @brief  Store the raw snapshot and update the classified status.
 * @param  filter: Filter instance
 * @param  gps: Raw GPS snapshot
 * @retval New status
 */
gps_filter_status_t gps_filter_update(gps_filter_t *filter, const hal_gps_info_t *gps);

/**
 * @brief  Get the latest raw snapshot.
 * @param  filter: Filter instance
 * @retval Pointer to the stored snapshot, or NULL when filter is NULL
 */
const hal_gps_info_t *gps_filter_get_fix(const gps_filter_t *filter);

/**
 * @brief  Check whether the current status is usable for navigation.
 * @param  filter: Filter instance
 * @retval true when the status is UNSTABLE or FIXED
 */
bool gps_filter_is_usable(const gps_filter_t *filter);

#ifdef __cplusplus
}
#endif
