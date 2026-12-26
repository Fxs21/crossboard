#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_gps.h"
#include "sport_status.h"

typedef struct sport_status_calc_t sport_status_calc_t;

struct sport_status_calc_t {
    sport_status_t status;
    bool has_position;
    double prev_latitude;
    double prev_longitude;
};

void sport_status_calc_init(sport_status_calc_t *calc);

uint32_t sport_status_calc_elapsed_ms(uint32_t now_ms, uint32_t last_ms);

double sport_status_calc_distance_m(double latitude_1, double longitude_1, double latitude_2,
                                    double longitude_2);

void sport_status_calc_update(sport_status_calc_t *calc, const hal_gps_info_t *gps,
                              uint32_t elapsed_ms);
