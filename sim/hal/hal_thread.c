#include "hal_thread.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

struct hal_thread {
    pthread_t id;
    hal_thread_fn_t fn;
    void *arg;
};

static void *thread_entry(void *param)
{
    struct hal_thread *thread = (struct hal_thread *)param;
    thread->fn(thread->arg);
    return NULL;
}

hal_thread_t hal_thread_start(hal_thread_fn_t fn, void *arg, const char *name, size_t stack_bytes)
{
    if (fn == NULL) {
        return NULL;
    }
    (void)name;
    (void)stack_bytes;
    struct hal_thread *thread = (struct hal_thread *)calloc(1, sizeof(*thread));
    if (thread == NULL) {
        return NULL;
    }
    thread->fn  = fn;
    thread->arg = arg;
    if (pthread_create(&thread->id, NULL, thread_entry, thread) != 0) {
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
    pthread_join(thread->id, NULL);
    free(thread);
}

void hal_thread_delay_ms(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec  = (time_t)(ms / 1000);
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
    }
}
