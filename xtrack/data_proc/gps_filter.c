#include "gps_filter.h"

#include <string.h>

#define MIN_USABLE_SATELLITES 3
#define STABLE_SATELLITES     8

void gps_filter_init(gps_filter_t *filter)
{
    if (filter == NULL) {
        return;
    }
    memset(filter, 0, sizeof(*filter));
    filter->status = GPS_FILTER_STATUS_NO_FIX;
}

gps_filter_status_t gps_filter_classify(const hal_gps_info_t *gps)
{
    if (gps == NULL || !gps->is_valid || gps->satellites < MIN_USABLE_SATELLITES) {
        return GPS_FILTER_STATUS_NO_FIX;
    }
    if (gps->satellites < STABLE_SATELLITES) {
        return GPS_FILTER_STATUS_UNSTABLE;
    }
    return GPS_FILTER_STATUS_FIXED;
}

gps_filter_status_t gps_filter_update(gps_filter_t *filter, const hal_gps_info_t *gps)
{
    if (filter == NULL) {
        return GPS_FILTER_STATUS_NO_FIX;
    }
    if (gps != NULL) {
        filter->fix = *gps;
    }
    filter->status = gps_filter_classify(gps);
    return filter->status;
}

const hal_gps_info_t *gps_filter_get_fix(const gps_filter_t *filter)
{
    if (filter == NULL) {
        return NULL;
    }
    return &filter->fix;
}

bool gps_filter_is_usable(const gps_filter_t *filter)
{
    if (filter == NULL) {
        return false;
    }
    return filter->status != GPS_FILTER_STATUS_NO_FIX;
}
