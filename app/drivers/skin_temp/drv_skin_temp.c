/* drv_skin_temp.c - see drv_skin_temp.h. */
#include "drv_skin_temp.h"
#include <stddef.h>

int16_t skin_temp_raw_to_c_x100(int16_t raw)
{
    int32_t num = (int32_t)raw * 100;
    return (int16_t)((num + (num >= 0 ? 64 : -64)) / 128);
}

bool skin_temp_plausible_c_x100(int16_t t_x100)
{
    return t_x100 >= 1000 && t_x100 <= 4500; /* 10.00..45.00 C */
}

int skin_temp_validate_rate(uint16_t period_s)
{
    if (period_s < 1u || period_s > 3600u) return BAND_EINVAL;
    return BAND_OK;
}

static uint16_t rate_s = 60u;

int skin_temp_set_rate(uint16_t period_s)
{
    int rc = skin_temp_validate_rate(period_s);
    if (rc) return rc;
    rate_s = period_s;
    return BAND_OK;
}

uint16_t skin_temp_get_rate(void) { return rate_s; }

/* Hardware: I2C binding lives in the platform slice (optional part,
 * may be absent); until then these return BAND_ENODEV. */
int skin_temp_init(void) { return BAND_ENODEV; }

int skin_temp_read_c_x100(int16_t *t)
{
    if (!t) return BAND_EINVAL;
    return BAND_ENODEV;
}
