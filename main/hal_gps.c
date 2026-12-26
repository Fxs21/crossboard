#include "hal_gps.h"

#include <string.h>

#include "bsp_gnss.h"

void hal_gps_init(void)
{
    /* The GNSS data path is wired up when a board with the module is tested. */
}

void hal_gps_get_info(hal_gps_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));

    const bsp_gnss_desc_t *desc = bsp_gnss_get_desc();
    if (desc == NULL || !desc->present) {
        return;
    }

    /* Present GNSS hardware is handled by the DoerS3 follow-up. */
}
