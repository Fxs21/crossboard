#pragma once

#include "data_center/data_center.h"
#include "data_proc/dp_sys_config.h"
#include "data_proc/sport_status.h"
#include "hal/hal_gps.h"
#include "pages/status_bar/status_bar.h"

typedef struct livemap_model_t livemap_model_t;

struct livemap_model_t {
    account_t *account;
    hal_gps_info_t gps_info;
    sport_status_t sport_status;
    sys_config_info_t sys_config;
};

void livemap_model_init(livemap_model_t *model, data_center_t *data_center);
void livemap_model_deinit(livemap_model_t *model);
int livemap_model_pull(livemap_model_t *model);
void livemap_model_set_status_bar_style(livemap_model_t *model, status_bar_style_t style);
