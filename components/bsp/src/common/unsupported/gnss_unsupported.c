#include "bsp_gnss.h"

#include "esp_check.h"

static const char *TAG = "bsp_gnss";

static const bsp_gnss_desc_t s_desc = {
    .present = false,
};

const bsp_gnss_desc_t *bsp_gnss_get_desc(void)
{
    return &s_desc;
}

esp_err_t bsp_gnss_open(bsp_gnss_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, TAG, "handle_out is null");
    *handle_out = NULL;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_gnss_close(bsp_gnss_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_gnss_read(bsp_gnss_handle_t handle, uint8_t *buf, size_t len, size_t *len_out, uint32_t timeout_ms)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(buf != NULL, ESP_ERR_INVALID_ARG, TAG, "buf is null");
    ESP_RETURN_ON_FALSE(len > 0, ESP_ERR_INVALID_ARG, TAG, "len is zero");
    ESP_RETURN_ON_FALSE(len_out != NULL, ESP_ERR_INVALID_ARG, TAG, "len_out is null");
    (void)timeout_ms;
    *len_out = 0;
    return ESP_ERR_NOT_SUPPORTED;
}
