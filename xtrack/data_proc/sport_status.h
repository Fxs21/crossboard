#pragma once

#include <stdint.h>

typedef struct sport_status_t sport_status_t;

struct sport_status_t {
    uint32_t last_tick_ms;
    float speed_kph;
    float max_speed_kph;
    float avg_speed_kph;
    float single_distance_m;
    uint32_t single_time_ms;
    float single_calorie;
    float total_distance_m;
    uint32_t total_time_ms;
};
