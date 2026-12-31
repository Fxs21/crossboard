/**
 * @file  dialplate_model.h
 * @brief Home screen data model -- debug snapshot from DataCenter nodes
 */
#pragma once

#include "data_center/data_center.h"
#include "hal/hal_clock.h"
#include "hal/hal_gps.h"
#include "hal/hal_power.h"
#include "hal/hal_storage.h"
#include "pages/status_bar/status_bar.h"

typedef struct dialplate_model_t dialplate_model_t;

struct dialplate_model_t {
    account_t *account;
    hal_clock_info_t clock_info;
    hal_gps_info_t gps_info;
    hal_power_info_t power_info;
    hal_storage_info_t storage_info;
};

void dialplate_model_init(dialplate_model_t *model, data_center_t *data_center);
void dialplate_model_deinit(dialplate_model_t *model);
void dialplate_model_pull(dialplate_model_t *model);
void dialplate_model_set_status_bar_style(dialplate_model_t *model, status_bar_style_t style);