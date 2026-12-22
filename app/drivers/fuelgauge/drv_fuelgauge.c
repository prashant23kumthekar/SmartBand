/* drv_fuelgauge.c - see drv_fuelgauge.h. */
#include "drv_fuelgauge.h"
#include <math.h>
#include <stddef.h>

/* Li-ion open-circuit discharge LUT: mV -> SoC %. */
static const struct { uint16_t mv; uint8_t soc; } lut[] = {
    { 3300u, 0u }, { 3500u, 5u }, { 3600u, 10u }, { 3700u, 25u },
    { 3750u, 40u }, { 3800u, 55u }, { 3900u, 70u }, { 4000u, 85u },
    { 4100u, 95u }, { 4200u, 100u },
};
#define LUT_N (sizeof(lut) / sizeof(lut[0]))

uint8_t fg_soc_from_vbat_mv(uint16_t mv, uint16_t load_ma)
{
    uint32_t eff = (uint32_t)mv +
                   ((uint32_t)load_ma * FG_R_INT_MOHM) / 1000u;
    size_t i;
    if (eff <= lut[0].mv) return lut[0].soc;
    if (eff >= lut[LUT_N - 1u].mv) return lut[LUT_N - 1u].soc;
    for (i = 1u; i < LUT_N; i++) {
        if (eff <= lut[i].mv) {
            uint32_t span_mv = (uint32_t)lut[i].mv - lut[i - 1u].mv;
            uint32_t span_soc = (uint32_t)lut[i].soc - lut[i - 1u].soc;
            uint32_t into = eff - lut[i - 1u].mv;
            return (uint8_t)(lut[i - 1u].soc +
                             (into * span_soc + span_mv / 2u) / span_mv);
        }
    }
    return lut[LUT_N - 1u].soc;
}

void fg_soc_filter_init(fg_soc_filter_t *f)
{
    if (f) { f->soc = 0u; f->init = false; }
}

uint8_t fg_soc_filter_update(fg_soc_filter_t *f, uint8_t raw_soc)
{
    if (!f) return raw_soc;
    if (raw_soc > 100u) raw_soc = 100u;
    if (!f->init) {
        f->soc = raw_soc;
        f->init = true;
    } else if (raw_soc > f->soc) {
        f->soc = (uint8_t)(f->soc + 1u);
    } else if (raw_soc < f->soc) {
        f->soc = (uint8_t)(f->soc - 1u);
    }
    return f->soc;
}

int fg_temp_c_x10_from_ntc_ohms(uint32_t ohms, int16_t *t_x10)
{
    double inv_t, t_c;
    if (!t_x10 || ohms == 0u) return BAND_EINVAL;
    /* Beta equation: 1/T = 1/T0 + ln(R/R0)/beta, T0 = 298.15 K. */
    inv_t = 1.0 / 298.15 + log((double)ohms / 10000.0) / 3950.0;
    t_c = 1.0 / inv_t - 273.15;
    *t_x10 = (int16_t)(t_c * 10.0 + (t_c >= 0.0 ? 0.5 : -0.5));
    return BAND_OK;
}

/* Hardware: ADC divider / gauge IC binding lives in the platform
 * slice; until then these return BAND_ENODEV on every build. */
int fg_init(void) { return BAND_ENODEV; }

int fg_get_vbat_mv(uint16_t *mv)
{
    if (!mv) return BAND_EINVAL;
    return BAND_ENODEV;
}

int fg_get_soc_pct(uint8_t *soc)
{
    if (!soc) return BAND_EINVAL;
    return BAND_ENODEV;
}

int fg_get_temp_c_x10(int16_t *t)
{
    if (!t) return BAND_EINVAL;
    return BAND_ENODEV;
}
