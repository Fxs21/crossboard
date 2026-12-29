#include "livemap_model.h"

#include <string.h>

#include "log.h"

#define TAG "livemap_model"

static int on_model_event(account_t *account, account_event_param_t *param)
{
    livemap_model_t *model = account->user_data;

    if (param->event != ACCOUNT_EVENT_PUB_PUBLISH) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    const char *publisher = param->tran->id;
    if (strcmp(publisher, "GPS") == 0) {
        if (param->size != sizeof(model->gps_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->gps_info, param->data, sizeof(model->gps_info));
    } else if (strcmp(publisher, "SportStatus") == 0) {
        if (param->size != sizeof(model->sport_status)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->sport_status, param->data, sizeof(model->sport_status));
    } else if (strcmp(publisher, "SysConfig") == 0) {
        if (param->size != sizeof(model->sys_config)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->sys_config, param->data, sizeof(model->sys_config));
    } else {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    return ACCOUNT_OK;
}

void livemap_model_init(livemap_model_t *model, data_center_t *data_center)
{
    memset(model, 0, sizeof(*model));

    model->account = account_create(data_center, "LiveMap", 0, model);
    if (model->account == NULL) {
        LOG_E(TAG, "cannot create LiveMap account");
        return;
    }

    if (!account_subscribe(model->account, "GPS")) {
        LOG_W(TAG, "cannot subscribe to GPS");
    }
    if (!account_subscribe(model->account, "SportStatus")) {
        LOG_W(TAG, "cannot subscribe to SportStatus");
    }
    if (!account_subscribe(model->account, "StatusBar")) {
        LOG_W(TAG, "cannot subscribe to StatusBar");
    }
    if (!account_subscribe(model->account, "SysConfig")) {
        LOG_W(TAG, "cannot subscribe to SysConfig");
    }

    account_set_callback(model->account, on_model_event);
}

void livemap_model_deinit(livemap_model_t *model)
{
    if (model->account != NULL) {
        account_destroy(model->account);
        model->account = NULL;
    }
}

int livemap_model_pull(livemap_model_t *model)
{
    if (model->account == NULL) {
        return ACCOUNT_ERR_PARAM;
    }

    account_pull(model->account, "GPS", &model->gps_info, sizeof(model->gps_info));
    account_pull(model->account, "SportStatus", &model->sport_status, sizeof(model->sport_status));
    account_pull(model->account, "SysConfig", &model->sys_config, sizeof(model->sys_config));
    return ACCOUNT_OK;
}

void livemap_model_set_status_bar_style(livemap_model_t *model, status_bar_style_t style)
{
    if (model->account == NULL) {
        return;
    }

    status_bar_info_t info;
    memset(&info, 0, sizeof(info));
    info.cmd         = STATUS_BAR_CMD_SET_STYLE;
    info.param.style = style;
    account_notify(model->account, "StatusBar", &info, sizeof(info));
}
