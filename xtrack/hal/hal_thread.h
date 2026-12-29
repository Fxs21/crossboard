/**
 * @file  hal_thread.h
 * @brief Minimal, complete platform worker-thread abstraction
 *
 * A thread is created with hal_thread_start(), runs its entry function once,
 * and is released by hal_thread_join().  The entry function does not return
 * while the thread should keep running; it returns when it has finished.
 * hal_thread_join() blocks the caller until the entry function has returned,
 * so the caller may free whatever resources the thread was using afterwards.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hal_thread *hal_thread_t;
typedef void (*hal_thread_fn_t)(void *arg);

/**
 * @brief  Create and start a worker thread
 * @param  fn: Entry point, runs once; it must return when the work is done
 * @param  arg: Opaque argument passed to fn
 * @param  name: Debug name (platform may truncate; copied by the HAL)
 * @param  stack_bytes: Stack size in bytes
 * @retval Thread handle, or NULL on failure
 */
hal_thread_t hal_thread_start(hal_thread_fn_t fn, void *arg, const char *name, size_t stack_bytes);

/**
 * @brief  Wait for a thread to finish and release its handle
 * @param  thread: Handle from hal_thread_start(); NULL is a no-op
 * @note   Must be called before the caller frees any memory the thread used.
 */
void hal_thread_join(hal_thread_t thread);

/**
 * @brief  Put the calling thread to sleep for at least the given time
 */
void hal_thread_delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif
