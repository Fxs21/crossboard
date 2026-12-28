/**
 * @file dp_track.c
 * @brief DataProc node -- record GPS positions into the dynamic track store
 */
#include "data_proc.h"

#include <string.h>

#include "dp_track.h"
#include "hal/hal_gps.h"
#include "hal/hal_map.h"
#include "log.h"
#include "map_coord.h"

#define TAG             "dp_track"
#define TRACK_PERIOD_MS 100

static track_store_t s_store;

static int on_track_event(account_t *account, account_event_param_t *param)
{
    if (param->event != ACCOUNT_EVENT_TIMER) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    hal_gps_info_t gps;
    memset(&gps, 0, sizeof(gps));
    if (account_pull(account, "GPS", &gps, sizeof(gps)) != ACCOUNT_OK || !gps.is_valid) {
        return ACCOUNT_OK;
    }

    hal_map_info_t map_info;
    hal_map_get_info(&map_info);
    int32_t pixel_x = 0;
    int32_t pixel_y = 0;
    map_coord_to_pixel(gps.latitude, gps.longitude, TRACK_STORE_LEVEL, map_info.wgs84 != 0,
                       &pixel_x, &pixel_y);
    track_store_push(&s_store, pixel_x, pixel_y);
    return ACCOUNT_OK;
}

void dp_track_init(account_t *account)
{
    track_store_init(&s_store, TRACK_STORE_DEFAULT_MAX_BYTES);
    if (account == NULL) {
        return;
    }
    if (!account_subscribe(account, "GPS")) {
        LOG_W(TAG, "cannot subscribe to GPS");
    }
    account_set_callback(account, on_track_event);
    account_set_timer_period(account, TRACK_PERIOD_MS);
    account_set_timer_enable(account, 1);
    LOG_I(TAG, "Track node initialised");
}

const track_store_t *dp_track_get_store(void)
{
    return &s_store;
}

void dp_track_reset(void)
{
    track_store_reset(&s_store);
}
