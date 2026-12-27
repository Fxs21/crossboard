#include "hal_imu.h"

#include <stdbool.h>
#include <string.h>

#include "bsp_imu.h"
#include "esp_log.h"

static const char *TAG = "hal_imu";
static bsp_imu_handle_t s_imu;

void hal_imu_init(void)
{
    if (s_imu != NULL) {
        return;
    }

    const bsp_imu_desc_t *desc = bsp_imu_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no IMU on this board");
        return;
    }

    esp_err_t ret = bsp_imu_open(&s_imu);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "IMU open failed: %s", esp_err_to_name(ret));
        s_imu = NULL;
        return;
    }
    ESP_LOGI(TAG, "IMU opened");
}

void hal_imu_get_info(hal_imu_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    if (s_imu == NULL) {
        return;
    }

    bool ready = false;
    if (bsp_imu_is_data_ready(s_imu, &ready) != ESP_OK || !ready) {
        return;
    }

    bsp_imu_data_t data;
    if (bsp_imu_read(s_imu, &data) != ESP_OK) {
        return;
    }

    out_info->valid        = 1;
    out_info->accel_mps2_x = data.accel_mps2_x;
    out_info->accel_mps2_y = data.accel_mps2_y;
    out_info->accel_mps2_z = data.accel_mps2_z;
    out_info->gyro_rads_x  = data.gyro_rads_x;
    out_info->gyro_rads_y  = data.gyro_rads_y;
    out_info->gyro_rads_z  = data.gyro_rads_z;
}
