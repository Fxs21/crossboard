#include "time_format.h"

#include <stdio.h>

void time_format_duration_ms(uint64_t elapsed_ms, char *out_text, size_t out_size)
{
    if (out_text == NULL || out_size == 0) {
        return;
    }

    const uint64_t total_seconds = elapsed_ms / 1000;
    const uint64_t hours         = total_seconds / 3600;
    const uint64_t minutes       = (total_seconds / 60) % 60;
    const uint64_t seconds       = total_seconds % 60;

    snprintf(out_text, out_size, "%llu:%02llu:%02llu", (unsigned long long)hours,
             (unsigned long long)minutes, (unsigned long long)seconds);
}
