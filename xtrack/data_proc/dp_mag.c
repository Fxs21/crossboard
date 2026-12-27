/**
 * @file dp_mag.c
 * @brief DataProc node -- Magnetometer
 */
#include "data_proc.h"

#include <string.h>

#include "hal/hal_mag.h"
#include "log.h"

#define TAG "dp_mag"

#define PUBLISH_PERIOD_MS 1000

static int on_mag_event(account_t *account, account_event_param_t *param)
{
    switch (param->event) {
    case ACCOUNT_EVENT_TIMER: {
        hal_mag_info_t mag;
        hal_mag_get_info(&mag);

        account_err_t ret = account_commit(account, &mag, sizeof(mag));
        if (ret != ACCOUNT_OK) {
            LOG_W(TAG, "commit failed: %d", ret);
            return ret;
        }

        ret = account_publish(account);
        if (ret != ACCOUNT_OK && ret != ACCOUNT_FAIL) {
            LOG_W(TAG, "publish failed: %d", ret);
        }
        return ACCOUNT_OK;
    }

    case ACCOUNT_EVENT_SUB_PULL: {
        if (param->size != sizeof(hal_mag_info_t)) {
            return ACCOUNT_ERR_SIZE;
        }
        hal_mag_get_info((hal_mag_info_t *)param->data);
        return ACCOUNT_OK;
    }

    default:
        return ACCOUNT_ERR_UNSUPPORTED;
    }
}

void dp_mag_init(account_t *account)
{
    account_set_callback(account, on_mag_event);
    account_set_timer_period(account, PUBLISH_PERIOD_MS);
    account_set_timer_enable(account, 1);

    LOG_I(TAG, "MAG node initialised");
}
