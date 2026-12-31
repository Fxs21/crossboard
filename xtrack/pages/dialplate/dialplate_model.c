/**
 * @file  dialplate_model.c
 * @brief Home screen data model -- debug snapshot from DataCenter nodes
 */
#include "dialplate_model.h"

#include <stddef.h>
#include <string.h>

#include "log.h"

#define TAG "dialplate_model"

typedef struct {
    const char *id;
    size_t offset;
    size_t size;
} dialplate_field_t;

static const dialplate_field_t s_fields[] = {
    {"Clock", offsetof(dialplate_model_t, clock_info), sizeof(hal_clock_info_t)},
    {"GPS", offsetof(dialplate_model_t, gps_info), sizeof(hal_gps_info_t)},
    {"Power", offsetof(dialplate_model_t, power_info), sizeof(hal_power_info_t)},
    {"Storage", offsetof(dialplate_model_t, storage_info), sizeof(hal_storage_info_t)},
};

static const dialplate_field_t *find_field(const char *id)
{
    for (size_t i = 0; i < sizeof(s_fields) / sizeof(s_fields[0]); i++) {
        if (strcmp(s_fields[i].id, id) == 0) {
            return &s_fields[i];
        }
    }
    return NULL;
}

static int on_model_event(account_t *account, account_event_param_t *param)
{
    dialplate_model_t *model = account->user_data;

    if (param->event != ACCOUNT_EVENT_PUB_PUBLISH) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }
    const dialplate_field_t *field = find_field(param->tran->id);
    if (field == NULL) {
        return ACCOUNT_ERR_UNSUPPORTED;
    }
    if (param->size != field->size) {
        return ACCOUNT_ERR_SIZE;
    }
    memcpy((uint8_t *)model + field->offset, param->data, field->size);
    return ACCOUNT_OK;
}

void dialplate_model_init(dialplate_model_t *model, data_center_t *data_center)
{
    memset(model, 0, sizeof(*model));

    model->account = account_create(data_center, "Dialplate", 0, model);
    if (model->account == NULL) {
        LOG_E(TAG, "cannot create Dialplate account");
        return;
    }
    for (size_t i = 0; i < sizeof(s_fields) / sizeof(s_fields[0]); i++) {
        if (!account_subscribe(model->account, s_fields[i].id)) {
            LOG_W(TAG, "cannot subscribe to %s", s_fields[i].id);
        }
    }
    if (!account_subscribe(model->account, "StatusBar")) {
        LOG_W(TAG, "cannot subscribe to StatusBar");
    }
    account_set_callback(model->account, on_model_event);
}

void dialplate_model_deinit(dialplate_model_t *model)
{
    if (model->account != NULL) {
        account_destroy(model->account);
        model->account = NULL;
    }
}

void dialplate_model_pull(dialplate_model_t *model)
{
    if (model->account == NULL) {
        return;
    }
    for (size_t i = 0; i < sizeof(s_fields) / sizeof(s_fields[0]); i++) {
        account_pull(model->account, s_fields[i].id, (uint8_t *)model + s_fields[i].offset,
                     (uint32_t)s_fields[i].size);
    }
}

void dialplate_model_set_status_bar_style(dialplate_model_t *model, status_bar_style_t style)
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