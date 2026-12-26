#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void time_format_duration_ms(uint64_t elapsed_ms, char *out_text, size_t out_size);

#ifdef __cplusplus
}
#endif
