#include "hal_mag.h"

#include <string.h>

void hal_mag_init(void)
{
    /* AuraS3 and DoerS3 have no magnetometer hardware. */
}

void hal_mag_get_info(hal_mag_info_t *out_info)
{
    if (out_info == NULL) {
        return;
    }
    memset(out_info, 0, sizeof(*out_info));
}
