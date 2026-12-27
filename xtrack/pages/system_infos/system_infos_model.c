#include "system_infos_model.h"

#include <string.h>

#include "log.h"

#define TAG "system_infos_model"

static int on_model_event(account_t *account, account_event_param_t *param)
{
    system_infos_model_t *model = account->user_data;

    if (param->event != ACCOUNT_EVENT_PUB_PUBLISH) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    const char *publisher = param->tran->id;
    if (strcmp(publisher, "Clock") == 0) {
        if (param->size != sizeof(model->clock_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->clock_info, param->data, sizeof(model->clock_info));
    } else if (strcmp(publisher, "GPS") == 0) {
        if (param->size != sizeof(model->gps_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->gps_info, param->data, sizeof(model->gps_info));
    } else if (strcmp(publisher, "IMU") == 0) {
        if (param->size != sizeof(model->imu_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->imu_info, param->data, sizeof(model->imu_info));
    } else if (strcmp(publisher, "MAG") == 0) {
        if (param->size != sizeof(model->mag_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->mag_info, param->data, sizeof(model->mag_info));
    } else if (strcmp(publisher, "Power") == 0) {
        if (param->size != sizeof(model->power_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->power_info, param->data, sizeof(model->power_info));
    } else if (strcmp(publisher, "Storage") == 0) {
        if (param->size != sizeof(model->storage_info)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->storage_info, param->data, sizeof(model->storage_info));
    } else if (strcmp(publisher, "SportStatus") == 0) {
        if (param->size != sizeof(model->sport_status)) {
            return ACCOUNT_ERR_SIZE;
        }
        memcpy(&model->sport_status, param->data, sizeof(model->sport_status));
    } else {
        return ACCOUNT_ERR_UNSUPPORTED;
    }

    return ACCOUNT_OK;
}

void system_infos_model_init(system_infos_model_t *model, data_center_t *data_center)
{
    memset(model, 0, sizeof(*model));

    model->account = account_create(data_center, "SystemInfos", 0, model);
    if (model->account == NULL) {
        LOG_E(TAG, "cannot create SystemInfos account");
        return;
    }

    if (!account_subscribe(model->account, "Clock")) {
        LOG_W(TAG, "cannot subscribe to Clock");
    }
    if (!account_subscribe(model->account, "GPS")) {
        LOG_W(TAG, "cannot subscribe to GPS");
    }
    if (!account_subscribe(model->account, "IMU")) {
        LOG_W(TAG, "cannot subscribe to IMU");
    }
    if (!account_subscribe(model->account, "MAG")) {
        LOG_W(TAG, "cannot subscribe to MAG");
    }
    if (!account_subscribe(model->account, "Power")) {
        LOG_W(TAG, "cannot subscribe to Power");
    }
    if (!account_subscribe(model->account, "Storage")) {
        LOG_W(TAG, "cannot subscribe to Storage");
    }
    if (!account_subscribe(model->account, "SportStatus")) {
        LOG_W(TAG, "cannot subscribe to SportStatus");
    }
    if (!account_subscribe(model->account, "StatusBar")) {
        LOG_W(TAG, "cannot subscribe to StatusBar");
    }

    account_set_callback(model->account, on_model_event);
}

void system_infos_model_deinit(system_infos_model_t *model)
{
    if (model->account != NULL) {
        account_destroy(model->account);
        model->account = NULL;
    }
}

int system_infos_model_pull(system_infos_model_t *model)
{
    if (model->account == NULL) {
        return ACCOUNT_ERR_PARAM;
    }

    const struct {
        const char *id;
        void *data;
        uint32_t size;
    } pulls[] = {
        {"Clock", &model->clock_info, sizeof(model->clock_info)},
        {"GPS", &model->gps_info, sizeof(model->gps_info)},
        {"IMU", &model->imu_info, sizeof(model->imu_info)},
        {"MAG", &model->mag_info, sizeof(model->mag_info)},
        {"Power", &model->power_info, sizeof(model->power_info)},
        {"Storage", &model->storage_info, sizeof(model->storage_info)},
        {"SportStatus", &model->sport_status, sizeof(model->sport_status)},
    };

    for (size_t i = 0; i < sizeof(pulls) / sizeof(pulls[0]); i++) {
        account_pull(model->account, pulls[i].id, pulls[i].data, pulls[i].size);
    }
    return ACCOUNT_OK;
}

void system_infos_model_set_status_bar_style(system_infos_model_t *model, status_bar_style_t style)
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
