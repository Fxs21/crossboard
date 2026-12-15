#include "bsp_pmu.h"

#include "esp_check.h"

static const char *TAG = "bsp_pmu";

static const bsp_pmu_desc_t s_desc = {
    .present = false,
};

const bsp_pmu_desc_t *bsp_pmu_get_desc(void)
{
    return &s_desc;
}

esp_err_t bsp_pmu_open(bsp_pmu_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, TAG, "handle_out is null");
    *handle_out = NULL;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_pmu_close(bsp_pmu_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_pmu_get_status(bsp_pmu_handle_t handle, bsp_pmu_status_t *status_out)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(status_out != NULL, ESP_ERR_INVALID_ARG, TAG, "status_out is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_pmu_get_events(bsp_pmu_handle_t handle, bsp_pmu_event_t *events_out, bool clear)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(events_out != NULL, ESP_ERR_INVALID_ARG, TAG, "events_out is null");
    (void)clear;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_pmu_power_off(bsp_pmu_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    return ESP_ERR_NOT_SUPPORTED;
}
