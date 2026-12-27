#pragma once

#include "data_center/data_center.h"
#include "data_proc/sport_status.h"
#include "hal/hal_clock.h"
#include "hal/hal_gps.h"
#include "hal/hal_imu.h"
#include "hal/hal_mag.h"
#include "hal/hal_power.h"
#include "hal/hal_storage.h"
#include "pages/status_bar/status_bar.h"

typedef struct system_infos_model_t system_infos_model_t;

struct system_infos_model_t {
    account_t *account;
    hal_clock_info_t clock_info;
    hal_gps_info_t gps_info;
    hal_imu_info_t imu_info;
    hal_mag_info_t mag_info;
    hal_power_info_t power_info;
    hal_storage_info_t storage_info;
    sport_status_t sport_status;
};

void system_infos_model_init(system_infos_model_t *model, data_center_t *data_center);
void system_infos_model_deinit(system_infos_model_t *model);
int system_infos_model_pull(system_infos_model_t *model);
void system_infos_model_set_status_bar_style(system_infos_model_t *model, status_bar_style_t style);
