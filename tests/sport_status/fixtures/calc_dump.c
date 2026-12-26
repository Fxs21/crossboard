// Dump this repository's SportStatus calculation for a sequence of GPS fixes.
// Output columns match fixtures/upstream_reference.cpp for direct comparison.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hal/hal_gps.h"
#include "sport_status_calc.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <updates.csv>\n", argv[0]);
        return 2;
    }

    FILE *input = fopen(argv[1], "r");
    if (input == NULL) {
        perror(argv[1]);
        return 1;
    }

    sport_status_calc_t calc;
    sport_status_calc_init(&calc);
    uint32_t previous_ms = 0;

    printf("elapsed_ms,speed_kph,max_speed_kph,avg_speed_kph,single_distance_m,"
           "single_time_ms,single_calorie,total_distance_m,total_time_ms\n");

    char line[256];
    bool first_line = true;
    while (fgets(line, sizeof(line), input) != NULL) {
        if (first_line) {
            first_line = false;
            if (strstr(line, "elapsed_ms") != NULL) {
                continue;
            }
        }

        uint32_t elapsed_ms = 0;
        hal_gps_info_t gps;
        memset(&gps, 0, sizeof(gps));
        int satellites = 0;
        int is_valid   = 0;
        if (sscanf(line, "%u,%lf,%lf,%f,%d,%d", &elapsed_ms, &gps.latitude, &gps.longitude,
                   &gps.speed, &satellites, &is_valid) != 6) {
            continue;
        }
        gps.satellites = (int16_t)satellites;
        gps.is_valid   = (uint8_t)(is_valid != 0);

        // The first row is the first SportStatus update, 500 ms after init.
        sport_status_calc_update(&calc, &gps, elapsed_ms - previous_ms);
        previous_ms = elapsed_ms;

        const sport_status_t *status = &calc.status;
        printf("%u,%.9g,%.9g,%.9g,%.9g,%llu,%.9g,%.9g,%llu\n", elapsed_ms,
               (double)status->speed_kph, (double)status->max_speed_kph,
               (double)status->avg_speed_kph, (double)status->single_distance_m,
               (unsigned long long)status->single_time_ms, (double)status->single_calorie,
               (double)status->total_distance_m, (unsigned long long)status->total_time_ms);
    }

    fclose(input);
    return 0;
}
