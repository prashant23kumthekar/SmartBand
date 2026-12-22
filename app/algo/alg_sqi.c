#include "alg_sqi.h"
#include <math.h>

/* Reference scales (plan 30.8: PI_REF, PROM_REF, MOT_REF, weights b0..b5) */
#define PI_REF   2.0f    /* PI% at which perfusion term saturates */
#define MOT_REF  0.02f   /* g^2 motion energy halving-ish scale */

uint8_t sqi_compute(const sqi_in_t *in)
{
    if (!in) return 0;
    /* Perfusion: log-ish ramp, 0 at 0.05%, saturating near PI_REF. */
    float t_pi = alg_clampf(logf(1.0f + in->pi_pct / 0.1f) /
                            logf(1.0f + PI_REF / 0.1f), 0.0f, 1.0f);
    float t_prom = alg_clampf(in->spec_prominence / 0.6f, 0.0f, 1.0f);
    float t_mot = expf(-in->motion_energy / MOT_REF);
    float sum = 0.30f * t_pi + 0.30f * t_prom + 0.20f * t_mot;
    float wsum = 0.80f;
    if (in->hr_agree >= 0.0f) {
        sum += 0.10f * alg_clampf(in->hr_agree, 0.0f, 1.0f);
        wsum += 0.10f;
    }
    if (in->pd_agree_bpm >= 0.0f) { /* Rev B term, weight b5 */
        float t_pd = 1.0f - alg_clampf(fabsf(in->pd_agree_bpm) / 8.0f,
                                       0.0f, 1.0f);
        sum += 0.10f * t_pd;
        wsum += 0.10f;
    }
    float s = sum / wsum;
    /* Hard gates: no perfusion or no spectral peak => not publishable
     * regardless of how still the wrist is. */
    if (in->pi_pct < 0.05f) s = fminf(s, 0.20f);
    if (in->spec_prominence < 0.08f) s = fminf(s, 0.30f);
    return (uint8_t)(100.0f * alg_clampf(s, 0.0f, 1.0f) + 0.5f);
}

bool sqi_hr_publishable(uint8_t sqi, uint8_t thr)
{
    return sqi >= thr;
}
