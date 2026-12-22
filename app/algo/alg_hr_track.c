#include "alg_hr_track.h"
#include <math.h>
#include <string.h>

#define HR_STEP_BPM   0.5f
#define HR_MAX_STEPS  361 /* 40..200 bpm at 0.5, plus margin */
#define PROM_MIN      0.08f
#define CAD_PENALTY   0.05f /* score multiplier at cadence coincidence */

int hr_track_init(hr_track_t *h, const hr_cfg_t *c)
{
    if (!h || !c || c->fs <= 0.0f) return BAND_EINVAL;
    memset(h, 0, sizeof(*h));
    h->cfg = *c;
    if (h->cfg.min_bpm <= 0.0f) h->cfg.min_bpm = 40.0f;
    if (h->cfg.max_bpm <= h->cfg.min_bpm) h->cfg.max_bpm = 200.0f;
    if (h->cfg.max_slew_bpm_s <= 0.0f) h->cfg.max_slew_bpm_s = 3.0f;
    if (h->cfg.hop_s <= 0.0f) h->cfg.hop_s = 1.0f;
    return BAND_OK;
}

void hr_track_reset(hr_track_t *h)
{
    if (!h) return;
    hr_cfg_t cfg = h->cfg;
    (void)hr_track_init(h, &cfg);
}

void hr_track_set_beat_hr(hr_track_t *h, float beat_hr_bpm)
{
    if (h) h->beat_hr_bpm = beat_hr_bpm;
}

/* Cadence = strongest accel-magnitude spectral peak in 60..220 spm,
 * if it is prominent; 0 otherwise. */
static float detect_cadence(const hr_track_t *h, const float *acc, size_t n)
{
    if (!acc) return 0.0f;
    float power[161], total = 0.0f;
    int peak = 0;
    for (int i = 0; i < 161; i++) {
        power[i] = alg_goertzel_power(acc, n, h->cfg.fs,
                                      (60.0f + (float)i) / 60.0f);
        total += power[i];
        if (power[i] > power[peak]) peak = i;
    }
    float near = 0.0f; /* Hann main lobe spans several 1-bpm bins */
    for (int i = peak - 5; i <= peak + 5; i++)
        if (i >= 0 && i < 161) near += power[i];
    if (total <= 0.0f || near / total < 0.20f) return 0.0f;
    return 60.0f + (float)peak;
}

static float cadence_penalty(float bpm, float cadence)
{
    if (cadence <= 0.0f) return 1.0f;
    /* Penalise (not veto: HR legitimately crosses cadence) candidates
     * at cadence and its 2x / 0.5x harmonics. */
    const float harm[3] = { cadence, 2.0f * cadence, 0.5f * cadence };
    for (int i = 0; i < 3; i++) {
        float d = fabsf(bpm - harm[i]);
        if (d <= 3.0f) return CAD_PENALTY;
        if (d <= 9.0f) return 0.30f;
    }
    return 1.0f;
}

int hr_track_update(hr_track_t *h, const float *ppg_win,
                    const float *acc_mag_win, size_t n,
                    float *hr_bpm, float *spec_prominence,
                    float *agree_with_time_domain)
{
    if (!h || !ppg_win || n < (size_t)(2.0f * h->cfg.fs))
        return BAND_EINVAL;
    float power[HR_MAX_STEPS];
    int steps = (int)((h->cfg.max_bpm - h->cfg.min_bpm) / HR_STEP_BPM) + 1;
    if (steps > HR_MAX_STEPS) steps = HR_MAX_STEPS;
    float total = 0.0f;
    for (int i = 0; i < steps; i++) {
        float bpm = h->cfg.min_bpm + HR_STEP_BPM * (float)i;
        power[i] = alg_goertzel_power(ppg_win, n, h->cfg.fs, bpm / 60.0f);
        total += power[i];
    }
    h->cadence_spm = detect_cadence(h, acc_mag_win, n);
    /* Per-bin accel spectrum: candidates where accel energy is strong
     * relative to its own peak are motion, not pulse (main-lobe aware
     * form of the cadence penalty). */
    float acc_power[HR_MAX_STEPS];
    float acc_peak = 0.0f;
    if (acc_mag_win && h->cadence_spm > 0.0f) {
        for (int i = 0; i < steps; i++) {
            float bpm = h->cfg.min_bpm + HR_STEP_BPM * (float)i;
            acc_power[i] = alg_goertzel_power(acc_mag_win, n, h->cfg.fs,
                                              bpm / 60.0f);
            if (acc_power[i] > acc_peak) acc_peak = acc_power[i];
        }
    }
    float pred = h->initialized
               ? h->track_bpm + h->slope_bpm_s * h->cfg.hop_s : 0.0f;
    int peak = 0;
    float best_score = -1.0f;
    for (int i = 0; i < steps; i++) {
        float bpm = h->cfg.min_bpm + HR_STEP_BPM * (float)i;
        float score = power[i] * cadence_penalty(bpm, h->cadence_spm);
        if (acc_peak > 0.0f)
            score *= 1.0f - 0.95f * fminf(1.0f, acc_power[i] / acc_peak);
        if (h->initialized) { /* continuity prior, sigma 18 bpm */
            float d = (bpm - pred) / 18.0f;
            score *= expf(-0.5f * d * d);
        }
        /* Mild sub-harmonic guard: true HR usually has harmonic energy;
         * penalise a candidate whose double is much stronger. */
        int dbl = (int)((2.0f * bpm - h->cfg.min_bpm) / HR_STEP_BPM + 0.5f);
        if (dbl >= 0 && dbl < steps && power[dbl] > 6.0f * power[i])
            score *= 0.4f;
        if (score > best_score) { best_score = score; peak = i; }
    }
    float shift = 0.0f;
    if (peak > 0 && peak < steps - 1)
        shift = alg_parabolic_shift(logf(power[peak - 1] + 1e-12f),
                                    logf(power[peak] + 1e-12f),
                                    logf(power[peak + 1] + 1e-12f));
    float measured = h->cfg.min_bpm + HR_STEP_BPM * ((float)peak + shift);
    float near = 0.0f;
    for (int i = 0; i < steps; i++) {
        float bpm = h->cfg.min_bpm + HR_STEP_BPM * (float)i;
        if (fabsf(bpm - measured) <= 3.0f) near += power[i];
    }
    float prominence = total > 0.0f ? near / total : 0.0f;
    h->last_prominence = prominence;

    int rc = BAND_OK;
    if (!h->initialized) {
        h->track_bpm = measured;
        h->slope_bpm_s = 0.0f;
        h->initialized = true;
    } else if (prominence < PROM_MIN) {
        /* Coast on prediction; caller marks low confidence. */
        float prev = h->track_bpm;
        float max_step = h->cfg.max_slew_bpm_s * h->cfg.hop_s;
        h->track_bpm = prev + alg_clampf(pred - prev, -max_step, max_step);
        rc = BAND_EAGAIN;
    } else {
        float prev = h->track_bpm;
        float residual = alg_clampf(measured - pred, -30.0f, 30.0f);
        float gain = 0.35f + 0.45f * prominence; /* trust clean spectra */
        float next = pred + gain * residual;
        h->slope_bpm_s = alg_clampf(
            h->slope_bpm_s + 0.15f * residual / h->cfg.hop_s,
            -h->cfg.max_slew_bpm_s, h->cfg.max_slew_bpm_s);
        float max_step = h->cfg.max_slew_bpm_s * h->cfg.hop_s;
        h->track_bpm = prev + alg_clampf(next - prev, -max_step, max_step);
    }
    if (hr_bpm) *hr_bpm = h->track_bpm;
    if (spec_prominence) *spec_prominence = prominence;
    if (agree_with_time_domain) {
        *agree_with_time_domain = (h->beat_hr_bpm > 0.0f)
            ? alg_clampf(1.0f - fabsf(h->track_bpm - h->beat_hr_bpm) / 20.0f,
                         0.0f, 1.0f)
            : 0.5f; /* unknown: neutral */
    }
    return rc;
}
