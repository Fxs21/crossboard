#pragma once

#include "data_center/data_center.h"
#include "data_proc/sport_status.h"
#include "hal/hal_gps.h"
#include "pages/status_bar/status_bar.h"

typedef struct dialplate_model_t dialplate_model_t;

struct dialplate_model_t {
    account_t *account;
    hal_gps_info_t gps_info;
    sport_status_t sport_status;
};

void dialplate_model_init(dialplate_model_t *model, data_center_t *data_center);
void dialplate_model_deinit(dialplate_model_t *model);
int dialplate_model_pull_gps(dialplate_model_t *model);
int dialplate_model_pull_sport_status(dialplate_model_t *model);
void dialplate_model_set_status_bar_style(dialplate_model_t *model, status_bar_style_t style);
