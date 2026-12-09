#include "bsp_camera.h"

#include "esp_check.h"

static const char *TAG = "bsp_camera";

static const bsp_camera_desc_t s_desc = {
    .present = false,
};

const bsp_camera_desc_t *bsp_camera_get_desc(void)
{
    return &s_desc;
}

esp_err_t bsp_camera_open(bsp_camera_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, TAG, "handle_out is null");
    *handle_out = NULL;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_camera_close(bsp_camera_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_camera_capture(bsp_camera_handle_t handle, bsp_camera_frame_t *frame_out)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(frame_out != NULL, ESP_ERR_INVALID_ARG, TAG, "frame_out is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_camera_release_frame(bsp_camera_handle_t handle, const bsp_camera_frame_t *frame)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(frame != NULL, ESP_ERR_INVALID_ARG, TAG, "frame is null");
    return ESP_ERR_NOT_SUPPORTED;
}
