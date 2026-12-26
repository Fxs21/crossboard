#include "time_format.h"

#include <stdio.h>

void time_format_duration_ms(uint32_t elapsed_ms, char *out_text, size_t out_size)
{
    if (out_text == NULL || out_size == 0) {
        return;
    }

    const uint32_t total_seconds = elapsed_ms / 1000;
    const uint32_t hours         = total_seconds / 3600;
    const uint32_t minutes       = (total_seconds / 60) % 60;
    const uint32_t seconds       = total_seconds % 60;

    snprintf(out_text, out_size, "%u:%02u:%02u", (unsigned)hours, (unsigned)minutes,
             (unsigned)seconds);
}
