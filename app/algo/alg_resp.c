#include "alg_resp.h"
#include <math.h>
#include <string.h>

#define RESP_FS 4.0f

int resp_init(resp_t *r, float fs)
{
    if (!r || fs < 10.0f) return BAND_EINVAL;
    memset(r, 0, sizeof(*r));
    r->fs = fs;
    return BAND_OK;
}

void resp_reset(resp_t *r)
{
    if (r) (void)resp_init(r, r->fs);
}

static void series_push(float *series, uint16_t *n, float v)
{
    if (*n < RESP_BUF) series[(*n)++] = v;
    else {
        memmove(&series[0], &series[1], (RESP_BUF - 1) * sizeof(float));
        series[RESP_BUF - 1] = v;
    }
}

/* Dominant frequency in the breathing band + spectral purity. */
static float spectral_peak(const float *x, uint16_t n, float *purity)
{
    float best = 0.0f, total = 0.0f, best_f = 0.0f;
    for (float f = 0.10f; f <= 0.5001f; f += 0.0025f) {
        float p = alg_goertzel_power(x, n, RESP_FS, f);
        total += p;
        if (p > best) { best = p; best_f = f; }
    }
    /* Purity vs power within +-0.02 Hz of the peak (main lobe). */
    float near = 0.0f;
    for (float f = best_f - 0.02f; f <= best_f + 0.0201f; f += 0.0025f)
        if (f >= 0.10f && f <= 0.50f)
            near += alg_goertzel_power(x, n, RESP_FS, f);
    *purity = total > 0.0f ? alg_clampf(near / total, 0.0f, 1.0f) : 0.0f;
    return best_f * 60.0f; /* breaths/min */
}

int resp_process(resp_t *r, const float *ppg_filt, size_t n,
                 const beat_t *beats, size_t nb, resp_result_t *out)
{
    if (!r || !out) return BAND_EINVAL;
    if (ppg_filt) {
        /* RIAV: |PPG| envelope, low-passed, decimated to 4 Hz. */
        const float alpha = 1.0f - expf(-2.0f * ALG_PI * 0.6f / r->fs);
        const uint16_t decim = (uint16_t)(r->fs / RESP_FS + 0.5f);
        for (size_t i = 0; i < n; i++) {
            r->env_lp += alpha * (fabsf(ppg_filt[i]) - r->env_lp);
            r->decim_acc += r->env_lp;
            if (++r->decim_cnt >= decim) {
                series_push(r->env_series, &r->env_n,
                            r->decim_acc / (float)decim);
                r->decim_acc = 0.0f;
                r->decim_cnt = 0;
            }
        }
    }
    if (beats) {
        for (size_t i = 0; i < nb; i++) {
            if (beats[i].ibi_ms == 0) continue;
            if (r->ibi_t0_us == 0) r->ibi_t0_us = beats[i].t_us;
            /* Fill the 4 Hz grid up to this beat with the previous IBI
             * (zero-order hold resample of the RSA series). */
            uint64_t target = (beats[i].t_us - r->ibi_t0_us) / 250000u;
            float fill = r->last_ibi_ms > 0.0f ? r->last_ibi_ms
                                               : (float)beats[i].ibi_ms;
            while ((uint64_t)r->ibi_n < target &&
                   target - (uint64_t)r->ibi_n < RESP_BUF)
                series_push(r->ibi_series, &r->ibi_n, fill);
            if (target >= RESP_BUF) { /* long gap: restart series */
                r->ibi_n = 0;
                r->ibi_t0_us = beats[i].t_us;
            }
            series_push(r->ibi_series, &r->ibi_n, (float)beats[i].ibi_ms);
            r->last_ibi_ms = (float)beats[i].ibi_ms;
        }
    }
    if (r->env_n < 120 && r->ibi_n < 120) return BAND_EAGAIN; /* < 30 s */
    float pur_e = 0.0f, pur_i = 0.0f;
    r->riav_per_min = r->env_n >= 120
        ? spectral_peak(r->env_series, r->env_n, &pur_e) : 0.0f;
    r->rsa_per_min = r->ibi_n >= 120
        ? spectral_peak(r->ibi_series, r->ibi_n, &pur_i) : 0.0f;
    float fused, conf;
    if (r->riav_per_min > 0.0f && r->rsa_per_min > 0.0f) {
        float agree = 1.0f - alg_clampf(
            fabsf(r->riav_per_min - r->rsa_per_min) / 4.0f, 0.0f, 1.0f);
        fused = (r->riav_per_min * pur_e + r->rsa_per_min * pur_i) /
                (pur_e + pur_i + 1e-9f);
        conf = 0.5f * (pur_e + pur_i) * (0.4f + 0.6f * agree);
    } else if (r->riav_per_min > 0.0f) {
        fused = r->riav_per_min; conf = 0.7f * pur_e;
    } else {
        fused = r->rsa_per_min; conf = 0.7f * pur_i;
    }
    memset(out, 0, sizeof(*out));
    out->resp_x10 = (uint16_t)(fused * 10.0f + 0.5f);
    out->conf = (uint8_t)(100.0f * alg_clampf(conf, 0.0f, 1.0f) + 0.5f);
    return BAND_OK;
}
