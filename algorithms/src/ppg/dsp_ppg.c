#include "dsp_ppg.h"
#include "../common/band_types.h"
#include <math.h>
#include <string.h>

int dsp_ppg_init(dsp_ppg_t *d, const dsp_ppg_cfg_t *c)
{
    if (!d || !c || c->fs <= 0.0f) return -22; /* -EINVAL */
    memset(d, 0, sizeof(*d));
    d->fs = c->fs;
    float hp = c->hp_fc > 0.0f ? c->hp_fc : 0.3f;
    d->alpha_hp = 1.0f - expf(-2.0f * 3.14159265f * hp / c->fs);
    d->alpha_dc = 1.0f - expf(-2.0f * 3.14159265f * 0.1f / c->fs);
    return 0;
}

void dsp_ppg_reset(dsp_ppg_t *d)
{
    float fs = d->fs, a1 = d->alpha_dc, a2 = d->alpha_hp;
    memset(d, 0, sizeof(*d));
    d->fs = fs; d->alpha_dc = a1; d->alpha_hp = a2;
}

size_t dsp_ppg_push(dsp_ppg_t *d, const uint32_t *raw, const uint8_t *flags,
                    size_t n, float *filt, float *dc, float *pi_pct)
{
    unsigned max_bridge = (unsigned)(0.200f * d->fs); /* 200 ms */
    for (size_t i = 0; i < n; i++) {
        int bad = flags && (flags[i] & (FLAG_GAP | FLAG_AGC_TRANSIENT));
        float x;
        if (bad) {
            d->gap_len++;
            if (d->gap_len > max_bridge) { /* long gap: reset, pi = 0 */
                dsp_ppg_reset(d);
                filt[i] = 0.0f; dc[i] = 0.0f; pi_pct[i] = 0.0f;
                continue;
            }
            x = d->last_good; /* bridge short gap */
        } else {
            d->gap_len = 0;
            x = (float)raw[i];
            d->last_good = x;
        }
        if (!d->primed) { d->dc = x; d->hp_x_prev = x; d->primed = 1; }
        d->dc += d->alpha_dc * (x - d->dc);
        /* one-pole high-pass (DC removal); biquad BP cascade is the
         * production refinement, interface unchanged */
        d->hp_y = (1.0f - d->alpha_hp) * (d->hp_y + x - d->hp_x_prev);
        d->hp_x_prev = x;
        d->ac_rms += 0.01f * (fabsf(d->hp_y) - d->ac_rms);
        filt[i] = d->hp_y;
        dc[i] = d->dc;
        pi_pct[i] = d->dc > 1.0f ? 100.0f * d->ac_rms / d->dc : 0.0f;
    }
    return n;
}
