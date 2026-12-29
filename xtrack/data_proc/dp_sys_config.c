/**
 * @file dp_sys_config.c
 * @brief DataProc node -- SysConfig
 *
 * Holds runtime settings shared between modules.  Today it only carries the
 * default map centre (equivalent to upstream X-Track's SysConfig node and its
 * GPS longitude/latitude defaults), so the map page does not hard-code any
 * coordinates of its own.
 */
#include "data_proc.h"

#include <string.h>

#include "dp_sys_config.h"
#include "hal/hal_gps.h"
#include "log.h"

#define TAG              "dp_sys_config"
#define UPDATE_PERIOD_MS 1000

static sys_config_info_t s_config;

static int on_sys_config_event(account_t *account, account_event_param_t *param)
{
    if (param->event != ACCOUNT_EVENT_SUB_PULL) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    if (param->size != sizeof(sys_config_info_t)) {
        return ACCOUNT_ERR_SIZE;
    }
    memcpy(param->data, &s_config, sizeof(s_config));
    return ACCOUNT_OK;
}

void dp_sys_config_init(account_t *account)
{
    memset(&s_config, 0, sizeof(s_config));
    s_config.longitude = SYS_CONFIG_DEFAULT_LONGITUDE;
    s_config.latitude  = SYS_CONFIG_DEFAULT_LATITUDE;

    account_set_callback(account, on_sys_config_event);
    (void)account_commit(account, &s_config, sizeof(s_config));
    LOG_I(TAG, "SysConfig node initialised (default %.6f, %.6f)", (double)s_config.latitude,
          (double)s_config.longitude);
}
