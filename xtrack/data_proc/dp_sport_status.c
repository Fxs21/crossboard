#include "data_proc.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "hal/hal_gps.h"
#include "log.h"
#include "sport_status.h"

#define TAG                 "dp_sport_status"
#define PUBLISH_PERIOD_MS   500
#define WEIGHT_KG           65.0f
#define CALORIE_COEFFICIENT 0.5f
#define PI                  3.14159265f

static sport_status_t s_status;
static bool s_has_position;
static double s_prev_latitude;
static double s_prev_longitude;

static double distance_between_m(double latitude_1, double longitude_1, double latitude_2,
                                 double longitude_2)
{
    const double delta_latitude = (latitude_2 - latitude_1) * 111320.0;
    const double delta_longitude =
        (longitude_2 - longitude_1) * 111320.0 * cos(latitude_1 * PI / 180.0);
    return sqrt(delta_latitude * delta_latitude + delta_longitude * delta_longitude);
}

static void update_status(account_t *account)
{
    hal_gps_info_t gps;
    if (account_pull(account, "GPS", &gps, sizeof(gps)) != ACCOUNT_OK) {
        return;
    }

    const uint32_t now        = lv_tick_get();
    const uint32_t elapsed_ms = now - s_status.last_tick_ms;
    s_status.last_tick_ms     = now;

    float speed_kph = 0.0f;
    if (gps.is_valid && gps.satellites >= 3 && gps.speed > 1.0f) {
        speed_kph = gps.speed;
    }
    const bool signal_interruption = gps.is_valid && gps.satellites == 0;

    if (speed_kph > 0.0f || signal_interruption) {
        s_status.single_time_ms += elapsed_ms;
        s_status.total_time_ms += elapsed_ms;

        if (speed_kph > 0.0f) {
            if (s_has_position) {
                const double distance_m = distance_between_m(s_prev_latitude,
                                                             s_prev_longitude,
                                                             gps.latitude,
                                                             gps.longitude);
                s_status.single_distance_m += (float)distance_m;
                s_status.total_distance_m += (float)distance_m;
            }
            s_prev_latitude  = gps.latitude;
            s_prev_longitude = gps.longitude;
            s_has_position   = true;

            const float time_s     = (float)s_status.single_time_ms / 1000.0f;
            s_status.avg_speed_kph = time_s > 0.0f
                                         ? s_status.single_distance_m / time_s * 3.6f
                                         : 0.0f;
            if (speed_kph > s_status.max_speed_kph) {
                s_status.max_speed_kph = speed_kph;
            }

            const float elapsed_s = (float)elapsed_ms / 1000.0f;
            s_status.single_calorie +=
                speed_kph * WEIGHT_KG * CALORIE_COEFFICIENT * elapsed_s / 3600.0f;
        }
    }

    s_status.speed_kph = speed_kph;

    if (account_commit(account, &s_status, sizeof(s_status)) == ACCOUNT_OK) {
        account_publish(account);
    }
}

static int on_sport_status_event(account_t *account, account_event_param_t *param)
{
    if (param->event == ACCOUNT_EVENT_TIMER) {
        update_status(account);
        return ACCOUNT_OK;
    }

    if (param->event == ACCOUNT_EVENT_SUB_PULL) {
        if (param->size != sizeof(s_status)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(param->data, &s_status, param->size);
        return ACCOUNT_OK;
    }

    return ACCOUNT_ERR_UNSUPPORTED;
}

void dp_sport_status_init(account_t *account)
{
    memset(&s_status, 0, sizeof(s_status));
    s_status.last_tick_ms = lv_tick_get();

    if (!account_subscribe(account, "GPS")) {
        LOG_W(TAG, "cannot subscribe to GPS");
    }

    account_set_callback(account, on_sport_status_event);
    account_set_timer_period(account, PUBLISH_PERIOD_MS);
    account_set_timer_enable(account, 1);

    LOG_I(TAG, "SportStatus node initialised");
}
