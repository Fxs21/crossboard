#include "bsp_rtc.h"

#include "esp_check.h"

static const char *TAG = "bsp_rtc";

static const bsp_rtc_desc_t s_desc = {
    .present = false,
};

const bsp_rtc_desc_t *bsp_rtc_get_desc(void)
{
    return &s_desc;
}

esp_err_t bsp_rtc_open(bsp_rtc_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, TAG, "handle_out is null");
    *handle_out = NULL;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_rtc_close(bsp_rtc_handle_t rtc)
{
    ESP_RETURN_ON_FALSE(rtc != NULL, ESP_ERR_INVALID_ARG, TAG, "rtc is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_rtc_get_time(bsp_rtc_handle_t rtc, bsp_rtc_time_t *time_out, bool *valid_out)
{
    ESP_RETURN_ON_FALSE(rtc != NULL, ESP_ERR_INVALID_ARG, TAG, "rtc is null");
    ESP_RETURN_ON_FALSE(time_out != NULL, ESP_ERR_INVALID_ARG, TAG, "time_out is null");
    ESP_RETURN_ON_FALSE(valid_out != NULL, ESP_ERR_INVALID_ARG, TAG, "valid_out is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_rtc_set_time(bsp_rtc_handle_t rtc, const bsp_rtc_time_t *time)
{
    ESP_RETURN_ON_FALSE(rtc != NULL, ESP_ERR_INVALID_ARG, TAG, "rtc is null");
    ESP_RETURN_ON_FALSE(time != NULL, ESP_ERR_INVALID_ARG, TAG, "time is null");
    return ESP_ERR_NOT_SUPPORTED;
}
