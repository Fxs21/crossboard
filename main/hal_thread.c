#include "hal_thread.h"

#include <stdlib.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "hal_thread";

#define HAL_THREAD_DEFAULT_STACK 4096
#define HAL_THREAD_DEFAULT_PRIO  1

struct hal_thread {
    TaskHandle_t task;
    hal_thread_fn_t fn;
    void *arg;
};

static void thread_entry(void *param)
{
    struct hal_thread *thread = (struct hal_thread *)param;
    thread->fn(thread->arg);
    /* A task has no pthread-style join in FreeRTOS; deleting itself keeps the
     * handle readable (state eDeleted) until hal_thread_join() frees it. */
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
    if (stack_bytes < HAL_THREAD_DEFAULT_STACK) {
        stack_bytes = HAL_THREAD_DEFAULT_STACK;
    }
    const uint32_t depth =
        (uint32_t)((stack_bytes + sizeof(StackType_t) - 1) / sizeof(StackType_t));
    const BaseType_t ret = xTaskCreate(thread_entry, name != NULL ? name : "hal_thread", depth,
                                       thread, HAL_THREAD_DEFAULT_PRIO, &thread->task);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "xTaskCreate failed");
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
    /* Wait until the worker has run itself to completion (self-deleted). */
    for (;;) {
        const eTaskState state = eTaskGetState(thread->task);
        if (state == eDeleted || state == eInvalid) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    free(thread);
}

void hal_thread_delay_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms > 0 ? ms : 1));
}
