#include "data_proc.h"

#include <string.h>

#include "hal/hal_gps.h"
#include "log.h"
#include "sport_status.h"
#include "sport_status_calc.h"

#define TAG               "dp_sport_status"
#define PUBLISH_PERIOD_MS 500

static sport_status_calc_t s_calc;

static void update_status(account_t *account)
{
    hal_gps_info_t gps;
    if (account_pull(account, "GPS", &gps, sizeof(gps)) != ACCOUNT_OK) {
        return;
    }

    const uint32_t now         = lv_tick_get();
    const uint32_t elapsed_ms  = sport_status_calc_elapsed_ms(now, s_calc.status.last_tick_ms);
    s_calc.status.last_tick_ms = now;
    sport_status_calc_update(&s_calc, &gps, elapsed_ms);

    if (account_commit(account, &s_calc.status, sizeof(s_calc.status)) == ACCOUNT_OK) {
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
        if (param->size != sizeof(s_calc.status)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(param->data, &s_calc.status, param->size);
        return ACCOUNT_OK;
    }

    return ACCOUNT_ERR_UNSUPPORTED;
}

void dp_sport_status_init(account_t *account)
{
    sport_status_calc_init(&s_calc);
    s_calc.status.last_tick_ms = lv_tick_get();

    if (!account_subscribe(account, "GPS")) {
        LOG_W(TAG, "cannot subscribe to GPS");
    }

    account_set_callback(account, on_sport_status_event);
    account_set_timer_period(account, PUBLISH_PERIOD_MS);
    account_set_timer_enable(account, 1);

    LOG_I(TAG, "SportStatus node initialised");
}
