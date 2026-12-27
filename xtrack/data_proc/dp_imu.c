/**
 * @file dp_imu.c
 * @brief DataProc node -- IMU
 */
#include "data_proc.h"

#include <string.h>

#include "hal/hal_imu.h"
#include "log.h"

#define TAG "dp_imu"

#define PUBLISH_PERIOD_MS 1000

static int on_imu_event(account_t *account, account_event_param_t *param)
{
    switch (param->event) {
    case ACCOUNT_EVENT_TIMER: {
        hal_imu_info_t imu;
        hal_imu_get_info(&imu);

        account_err_t ret = account_commit(account, &imu, sizeof(imu));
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
        if (param->size != sizeof(hal_imu_info_t)) {
            return ACCOUNT_ERR_SIZE;
        }
        hal_imu_get_info((hal_imu_info_t *)param->data);
        return ACCOUNT_OK;
    }

    default:
        return ACCOUNT_ERR_UNSUPPORTED;
    }
}

void dp_imu_init(account_t *account)
{
    account_set_callback(account, on_imu_event);
    account_set_timer_period(account, PUBLISH_PERIOD_MS);
    account_set_timer_enable(account, 1);

    LOG_I(TAG, "IMU node initialised");
}
