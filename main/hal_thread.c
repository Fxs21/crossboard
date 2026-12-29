#include "hal_thread.h"

#include <stdlib.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "hal_thread";

#define HAL_THREAD_DEFAULT_STACK 4096
#define HAL_THREAD_DEFAULT_PRIO  1

struct hal_thread {
    hal_thread_fn_t fn;
    void *arg;
    StaticSemaphore_t done_buf;
    SemaphoreHandle_t done;
};

static void thread_entry(void *param)
{
    struct hal_thread *thread = (struct hal_thread *)param;
    thread->fn(thread->arg);
    xSemaphoreGive(thread->done);
    vTaskDelete(NULL);
}

hal_thread_t hal_thread_start(hal_thread_fn_t fn, void *arg, const char *name, size_t stack_bytes)
{
    if (fn == NULL) {
        return NULL;
    }
    struct hal_thread *thread = (struct hal_thread *)calloc(1, sizeof(*thread));
    if (thread == NULL) {
        return NULL;
    }
    thread->fn  = fn;
    thread->arg = arg;
    thread->done = xSemaphoreCreateBinaryStatic(&thread->done_buf);
    if (thread->done == NULL) {
        free(thread);
        return NULL;
    }
    if (stack_bytes < HAL_THREAD_DEFAULT_STACK) {
        stack_bytes = HAL_THREAD_DEFAULT_STACK;
    }
    /* ESP-IDF xTaskCreate takes the stack depth in bytes, not words. */
    const BaseType_t ret = xTaskCreate(thread_entry, name != NULL ? name : "hal_thread",
                                       (uint32_t)stack_bytes, thread, HAL_THREAD_DEFAULT_PRIO, NULL);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "xTaskCreate failed");
        vSemaphoreDelete(thread->done);
        free(thread);
        return NULL;
    }
    return thread;
}

void hal_thread_join(hal_thread_t thread)
{
    if (thread == NULL) {
        return;
    }
    /* The worker signals completion right before deleting itself, so the
     * handle (and its TCB) may already be recycled by the idle task. */
    (void)xSemaphoreTake(thread->done, portMAX_DELAY);
    vSemaphoreDelete(thread->done);
    free(thread);
}

void hal_thread_delay_ms(uint32_t ms)
{
    uint32_t ticks = pdMS_TO_TICKS(ms > 0 ? ms : 1);
    if (ticks == 0) {
        ticks = 1; /* round up: never sleep zero ticks for a non-zero request */
    }
    vTaskDelay((TickType_t)ticks);
}
