#include "alg_sqi.h"
#include "../common/band_types.h"
#include <math.h>

static float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

uint8_t sqi_compute(const sqi_in_t *in)
{
    if (!in || (in->flags & FLAG_GAP)) return 0;
    float pi_term   = clamp01(in->pi_pct / 2.0f);          /* 2% PI = full */
    float spec_term = clamp01(in->spec_prominence);
    float agree = 0.5f;                                     /* neutral */
    if (in->hr_beat_bpm > 0.0f)
        agree = 1.0f - clamp01(fabsf(in->hr_fft_bpm - in->hr_beat_bpm) / 10.0f);
    float motion = 1.0f - clamp01(in->motion_energy / 0.25f);
    float pd = 1.0f;
    if (in->pd_agree_bpm >= 0.0f)                           /* §5.2 b5 term */
        pd = 1.0f - clamp01(in->pd_agree_bpm / 8.0f);
    float s = 0.30f * pi_term + 0.25f * spec_term + 0.20f * agree
            + 0.15f * motion + 0.10f * pd;
    if (in->flags & (FLAG_ALC_OVF | FLAG_LED_COMP)) s *= 0.5f;
    return (uint8_t)(100.0f * clamp01(s) + 0.5f);
}
