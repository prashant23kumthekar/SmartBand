#include "dsp_ppg.h"
#include <math.h>
#include <string.h>

int dsp_ppg_init(dsp_ppg_t *d, const dsp_ppg_cfg_t *c)
{
    if (!d || !c || c->fs <= 0.0f) return BAND_EINVAL;
    memset(d, 0, sizeof(*d));
    d->cfg = *c;
    if (d->cfg.hp_fc <= 0.0f) d->cfg.hp_fc = 0.3f;
    if (d->cfg.bp_lo <= 0.0f) d->cfg.bp_lo = 0.5f;
    if (d->cfg.bp_hi <= d->cfg.bp_lo) d->cfg.bp_hi = 5.0f;
    if (d->cfg.order == 0) d->cfg.order = 2;
    d->alpha_dc = 1.0f - expf(-2.0f * ALG_PI * d->cfg.hp_fc / d->cfg.fs);
    d->alpha_ac = 1.0f - expf(-2.0f * ALG_PI * 0.5f / d->cfg.fs);
    return biquad_design_butter_bp(&d->bp, d->cfg.fs, d->cfg.bp_lo,
                                   d->cfg.bp_hi, d->cfg.order);
}

void dsp_ppg_reset(dsp_ppg_t *d)
{
    if (!d) return;
    dsp_ppg_cfg_t cfg = d->cfg;
    (void)dsp_ppg_init(d, &cfg);
}

size_t dsp_ppg_push(dsp_ppg_t *d, const uint32_t *raw, const uint8_t *flags,
                    size_t n, float *filt, float *dc, float *pi_pct)
{
    if (!d || !raw) return 0;
    const uint16_t gap_max = (uint16_t)(0.2f * d->cfg.fs); /* 200 ms */
    const float clip = DSP_PPG_CLIP_FRAC * (float)PPG_FULL_SCALE_19BIT;
    for (size_t i = 0; i < n; i++) {
        uint8_t f = flags ? flags[i] : 0u;
        float x = (float)raw[i];
        bool bad = (f & (FLAG_GAP | FLAG_AGC_TRANSIENT)) != 0u;
        if (f & FLAG_PF) d->n_pf++;
        if (x >= clip) d->n_clip++;
        if (bad) {
            d->gap_len++;
            if (d->gap_len > gap_max) { /* long gap: reset, PI invalid */
                biquad_reset(&d->bp);
                d->ac_env = 0.0f;
                d->primed = false;
            }
            x = d->last_good; /* hold-bridge (streaming form of interp) */
        } else {
            d->gap_len = 0;
            d->last_good = x;
            if (!d->primed) { d->dc = x; d->primed = true; }
        }
        d->dc += d->alpha_dc * (x - d->dc);
        float ac = x - d->dc;
        d->ac_env += d->alpha_ac * (fabsf(ac) - d->ac_env);
        float y = biquad_step(&d->bp, ac);
        if (filt) filt[i] = y;
        if (dc) dc[i] = d->dc;
        if (pi_pct) {
            /* PI% = AC peak / DC; peak ~= mean|sin| * pi/2 */
            float pi = (d->dc > 1.0f && d->gap_len <= gap_max)
                     ? 100.0f * 1.5708f * d->ac_env / d->dc : 0.0f;
            pi_pct[i] = (x >= clip) ? 0.0f : pi;
        }
    }
    return n;
}
