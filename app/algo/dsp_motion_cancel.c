#include "dsp_motion_cancel.h"
#include <math.h>
#include <string.h>

int dsp_mc_init(dsp_mc_t *m, const dsp_mc_cfg_t *c)
{
    if (!m || !c || c->fs <= 0.0f) return BAND_EINVAL;
    memset(m, 0, sizeof(*m));
    m->cfg = *c;
    if (m->cfg.taps < 4) m->cfg.taps = 16;
    if (m->cfg.taps > DSP_MC_MAX_TAPS) m->cfg.taps = DSP_MC_MAX_TAPS;
    if (m->cfg.mu <= 0.0f || m->cfg.mu >= 2.0f) m->cfg.mu = 0.03f;
    if (m->cfg.eps <= 0.0f) m->cfg.eps = 1e-3f;
    return BAND_OK;
}

void dsp_mc_reset(dsp_mc_t *m)
{
    if (!m) return;
    dsp_mc_cfg_t cfg = m->cfg;
    (void)dsp_mc_init(m, &cfg);
}

void dsp_mc_freeze(dsp_mc_t *m, bool freeze)
{
    if (m) m->frozen = freeze;
}

size_t dsp_mc_process_ex(dsp_mc_t *m, const float *ppg, const float *ax,
                         const float *ay, const float *az,
                         const float *ref_extra, size_t n,
                         float *out, float *motion_energy)
{
    if (!m || !ppg || !ax || !ay || !az || !out) return 0;
    const int taps = m->cfg.taps;
    const int nref = ref_extra ? 5 : 4;
    const float alpha_g = 1.0f - expf(-2.0f * ALG_PI * 0.3f / m->cfg.fs);
    double e_acc = 0.0;
    if (!m->primed) {
        m->grav[0] = ax[0]; m->grav[1] = ay[0]; m->grav[2] = az[0];
        m->primed = true;
    }
    for (size_t i = 0; i < n; i++) {
        float a[3] = { ax[i], ay[i], az[i] };
        float hp[3];
        for (int k = 0; k < 3; k++) {
            m->grav[k] += alpha_g * (a[k] - m->grav[k]);
            hp[k] = (a[k] - m->grav[k]) * 0.001f; /* mg -> g */
        }
        float mag = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        float ref[5] = { hp[0], hp[1], hp[2], (mag - 1000.0f) * 0.001f,
                         ref_extra ? ref_extra[i] : 0.0f };
        float e = hp[0] * hp[0] + hp[1] * hp[1] + hp[2] * hp[2];
        e_acc += e;
        /* shift delay lines, newest first */
        for (int r = 0; r < nref; r++) {
            float *u = &m->u[r * DSP_MC_MAX_TAPS];
            memmove(&u[1], &u[0], (size_t)(taps - 1) * sizeof(float));
            u[0] = ref[r];
        }
        float yhat = 0.0f, power = 0.0f;
        for (int r = 0; r < nref; r++)
            for (int t = 0; t < taps; t++) {
                float u = m->u[r * DSP_MC_MAX_TAPS + t];
                yhat += m->w[r * DSP_MC_MAX_TAPS + t] * u;
                power += u * u;
            }
        float err = ppg[i] - yhat;
        out[i] = err;
        /* Freeze guard: no adaptation when frozen by the service or
         * when there is essentially no motion to learn from. */
        if (!m->frozen && e > 1e-6f) {
            float g = m->cfg.mu * err / (m->cfg.eps + power);
            for (int r = 0; r < nref; r++)
                for (int t = 0; t < taps; t++) {
                    float *w = &m->w[r * DSP_MC_MAX_TAPS + t];
                    *w = 0.99995f * (*w) + g * m->u[r * DSP_MC_MAX_TAPS + t];
                }
        }
    }
    /* EMA (tau ~1 s) so per-sample callers also get a stable value. */
    float block_e = n ? (float)(e_acc / (double)n) : 0.0f;
    float alpha_e = 1.0f - expf(-(float)n / m->cfg.fs);
    m->motion_energy += alpha_e * (block_e - m->motion_energy);
    if (motion_energy) *motion_energy = m->motion_energy;
    return n;
}

size_t dsp_mc_process(dsp_mc_t *m, const float *ppg, const float *ax,
                      const float *ay, const float *az, size_t n,
                      float *out, float *motion_energy)
{
    return dsp_mc_process_ex(m, ppg, ax, ay, az, NULL, n, out,
                             motion_energy);
}
