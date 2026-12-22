#include "alg_hrv.h"
#include <math.h>
#include <string.h>

int hrv_init(hrv_t *h, uint16_t window_s)
{
    if (!h) return BAND_EINVAL;
    memset(h, 0, sizeof(*h));
    h->window_s = window_s ? window_s : 300;
    return BAND_OK;
}

void hrv_reset(hrv_t *h)
{
    if (h) (void)hrv_init(h, h->window_s);
}

void hrv_add_beat(hrv_t *h, const beat_t *b, bool motion_ok)
{
    if (!h || !b) return;
    if (h->window_start_us == 0) h->window_start_us = b->t_us;
    h->last_beat_us = b->t_us;
    if (b->ibi_ms == 0) return; /* first beat carries no interval */
    if (!motion_ok || b->conf < 50 || b->ibi_ms < 300 || b->ibi_ms > 2000) {
        h->bad++;
        return;
    }
    float ibi = (float)b->ibi_ms;
    if (h->recent_n >= 3) {
        float scratch[5];
        float med = alg_median(scratch, h->recent, h->recent_n);
        if (med > 0.0f && fabsf(ibi - med) / med > 0.20f) {
            ibi = med; /* artefact correction, not rejection */
            h->corrected++;
        }
    }
    if (h->n < HRV_MAX_BEATS) h->ibi[h->n++] = ibi;
    h->good++;
    if (h->recent_n < 5) h->recent[h->recent_n++] = ibi;
    else {
        memmove(&h->recent[0], &h->recent[1], 4 * sizeof(float));
        h->recent[4] = ibi;
    }
}

bool hrv_ready(const hrv_t *h)
{
    if (!h || h->n < 30 || h->window_start_us == 0) return false;
    uint64_t span_us = h->last_beat_us - h->window_start_us;
    return span_us >= (uint64_t)h->window_s * 900000u; /* 90% of window */
}

int hrv_compute(hrv_t *h, hrv_window_t *out)
{
    if (!h || !out) return BAND_EINVAL;
    memset(out, 0, sizeof(*out));
    out->t_us = h->last_beat_us;
    uint32_t total = (uint32_t)h->good + h->bad;
    out->valid_pct = total ? (uint8_t)(100u * h->good / total) : 0;
    if (h->n < 30 || out->valid_pct < BAND_HRV_MIN_VALID_PCT)
        return BAND_EAGAIN;
    double mean = 0.0;
    for (uint16_t i = 0; i < h->n; i++) mean += h->ibi[i];
    mean /= h->n;
    double var = 0.0, diff_sq = 0.0;
    uint32_t nn50 = 0;
    for (uint16_t i = 0; i < h->n; i++) {
        double d = h->ibi[i] - mean;
        var += d * d;
        if (i > 0) {
            double dd = (double)h->ibi[i] - h->ibi[i - 1];
            diff_sq += dd * dd;
            if (fabs(dd) > 50.0) nn50++;
        }
    }
    out->rmssd_ms = (uint16_t)(sqrt(diff_sq / (h->n - 1)) + 0.5);
    out->sdnn_ms = (uint16_t)(sqrt(var / h->n) + 0.5);
    out->pnn50 = (uint8_t)(100u * nn50 / (h->n - 1));
    out->mean_hr = (uint8_t)(60000.0 / mean + 0.5);
    return BAND_OK;
}
