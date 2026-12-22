/* Host tests for app/algo (pure C99, no Zephyr). Synthetic signals
 * with known ground truth; asserts HR within 3 bpm, RMSSD within 10%,
 * SpO2 sane, resp within 1/min, fall detected/not, AGC converges.
 * Build: gcc -std=c99 -Wall -Wextra -Werror -Iapp/common -Iapp/algo \
 *        app/tests/host/test_algo.c app/algo/ALL.c -lm -o /tmp/test_algo */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "alg_common.h"
#include "dsp_ppg.h"
#include "dsp_motion_cancel.h"
#include "alg_hr_track.h"
#include "alg_sqi.h"
#include "alg_led_agc.h"
#include "alg_beat.h"
#include "alg_hrv.h"
#include "alg_spo2.h"
#include "alg_resp.h"
#include "alg_sleep_epoch.h"
#include "alg_kcal.h"
#include "alg_vo2.h"
#include "alg_fall.h"

static int failures;
#define CHECK(cond, ...) do { \
    if (!(cond)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                   printf(__VA_ARGS__); printf("\n"); failures++; } \
    else { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

/* Deterministic pseudo-noise in [-1,1). */
static float noise1(unsigned *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (float)((*seed >> 9) & 0x7fff) / 16384.0f - 1.0f;
}

/* Pulse waveform: fast rise, decay, dicrotic bump (phase 0..1). */
static float pulse_wave(float phase)
{
    float t = phase; /* in beats; assume ~1 s IBI shape scaled by phase */
    float v = expf(-t / 0.18f) * (1.0f - expf(-t / 0.05f));
    float d = (t - 0.32f) / 0.06f;
    return v + 0.25f * expf(-d * d);
}

#define FS 100
#define WIN (8 * FS)

/* Run dsp_ppg + hr_track over a synthetic raw PPG; returns final HR.
 * artifact_bpm > 0 adds a motion artefact + matching accel cadence. */
static float run_hr(float true_bpm, float artifact_bpm, float seconds,
                    float *prom_out, float *max_step_out)
{
    dsp_ppg_t dsp; dsp_ppg_cfg_t dc = { FS, 0.3f, 0.5f, 5.0f, 2 };
    dsp_ppg_init(&dsp, &dc);
    hr_track_t hr; hr_cfg_t hc = { FS, 8, 1024, 40, 200, 3.0f, 1.0f };
    hr_track_init(&hr, &hc);
    static float filt[WIN], acc[WIN];
    float hr_bpm = 0.0f, prev = 0.0f, max_step = 0.0f;
    unsigned seed = 42;
    int total = (int)(seconds * FS);
    for (int i = 0; i < total; i++) {
        float t = (float)i / FS;
        float phase = fmodf(t * true_bpm / 60.0f, 1.0f);
        float v = 200000.0f + 4000.0f * pulse_wave(phase) +
                  60.0f * noise1(&seed);
        float a = 1000.0f;
        if (artifact_bpm > 0.0f) {
            float s = sinf(2.0f * ALG_PI * artifact_bpm / 60.0f * t);
            v += 1800.0f * s;
            a += 350.0f * s;
        }
        uint32_t raw = (uint32_t)v;
        float f, dc_out, pi;
        dsp_ppg_push(&dsp, &raw, NULL, 1, &f, &dc_out, &pi);
        memmove(&filt[0], &filt[1], (WIN - 1) * sizeof(float));
        memmove(&acc[0], &acc[1], (WIN - 1) * sizeof(float));
        filt[WIN - 1] = f; acc[WIN - 1] = a;
        if (i >= WIN && (i % FS) == 0) {
            float prom, agree;
            hr_track_update(&hr, filt, acc, WIN, &hr_bpm, &prom, &agree);
            if (prom_out) *prom_out = prom;
            if (prev > 0.0f && fabsf(hr_bpm - prev) > max_step)
                max_step = fabsf(hr_bpm - prev);
            prev = hr_bpm;
        }
    }
    if (max_step_out) *max_step_out = max_step;
    return hr_bpm;
}

static void test_hr(void)
{
    float prom = 0.0f;
    float hr = run_hr(72.0f, 0.0f, 20.0f, &prom, NULL);
    CHECK(fabsf(hr - 72.0f) <= 3.0f, "HR clean: %.1f bpm (true 72, prom %.2f)",
          hr, prom);
    hr = run_hr(55.0f, 0.0f, 20.0f, NULL, NULL);
    CHECK(fabsf(hr - 55.0f) <= 3.0f, "HR low: %.1f bpm (true 55)", hr);
    hr = run_hr(130.0f, 0.0f, 20.0f, NULL, NULL);
    CHECK(fabsf(hr - 130.0f) <= 3.0f, "HR high: %.1f bpm (true 130)", hr);
    /* Cadence penalty: 90 spm artefact stronger than pulse harmonics
     * must not capture the tracker away from true 70 bpm. */
    hr = run_hr(70.0f, 90.0f, 24.0f, NULL, NULL);
    CHECK(fabsf(hr - 70.0f) <= 5.0f,
          "HR cadence-penalised: %.1f bpm (true 70, cadence 90)", hr);
}

static void test_slew(void)
{
    /* Signal jumps 60 -> 120 bpm; output must slew <= 3 bpm/s. */
    dsp_ppg_t dsp; dsp_ppg_cfg_t dc = { FS, 0.3f, 0.5f, 5.0f, 2 };
    dsp_ppg_init(&dsp, &dc);
    hr_track_t hr; hr_cfg_t hc = { FS, 8, 1024, 40, 200, 3.0f, 1.0f };
    hr_track_init(&hr, &hc);
    static float filt[WIN], acc[WIN];
    float hr_bpm = 0.0f, prev = 0.0f, max_step = 0.0f;
    for (int i = 0; i < 30 * FS; i++) {
        float t = (float)i / FS;
        float bpm = t < 15.0f ? 60.0f : 120.0f;
        float phase = fmodf(t * bpm / 60.0f, 1.0f);
        uint32_t raw = (uint32_t)(200000.0f + 4000.0f * pulse_wave(phase));
        float f;
        dsp_ppg_push(&dsp, &raw, NULL, 1, &f, NULL, NULL);
        memmove(&filt[0], &filt[1], (WIN - 1) * sizeof(float));
        filt[WIN - 1] = f; acc[WIN - 1] = 1000.0f;
        if (i >= WIN && (i % FS) == 0) {
            float prom, agree;
            hr_track_update(&hr, filt, acc, WIN, &hr_bpm, &prom, &agree);
            if (prev > 0.0f && fabsf(hr_bpm - prev) > max_step)
                max_step = fabsf(hr_bpm - prev);
            prev = hr_bpm;
        }
    }
    CHECK(max_step <= 3.01f, "HR slew clamp: max step %.2f bpm/s (<=3)",
          max_step);
    CHECK(hr_bpm > 75.0f, "HR slew: tracking upward after jump, %.1f", hr_bpm);
}

static void test_motion_cancel(void)
{
    dsp_mc_t mc; dsp_mc_cfg_t cfg = { 16, 0.03f, FS, 1e-3f };
    dsp_mc_init(&mc, &cfg);
    double resid = 0.0, art = 0.0;
    int counted = 0;
    for (int i = 0; i < 20 * FS; i++) {
        float t = (float)i / FS;
        float clean = 1000.0f * sinf(2.0f * ALG_PI * 1.2f * t);
        float motion = sinf(2.0f * ALG_PI * 2.0f * t);
        float ppg = clean + 800.0f * motion;
        float ax = 500.0f * motion, ay = 0.0f, az = 1000.0f, out, me;
        dsp_mc_process(&mc, &ppg, &ax, &ay, &az, 1, &out, &me);
        if (t >= 15.0f) {
            resid += (out - clean) * (out - clean);
            art += (800.0f * motion) * (800.0f * motion);
            counted++;
        }
    }
    double ratio = sqrt(resid / counted) / sqrt(art / counted);
    CHECK(ratio < 0.35, "NLMS motion cancel: residual/artefact %.2f (<0.35)",
          ratio);
    CHECK(mc.motion_energy > 0.01f, "motion energy reported: %.3f g^2",
          mc.motion_energy);
}

static float synth_ibi(int i)
{
    return 1000.0f + 40.0f * sinf(0.7f * (float)i) +
           25.0f * sinf(0.23f * (float)i + 1.0f);
}

static void test_beat_hrv(void)
{
    /* Beat detection on a pulse train with known varying IBIs. */
    beat_det_t bd; beat_init(&bd, FS);
    float beat_times[64]; int nb_true = 0;
    float t_acc = 0.5f;
    for (int i = 0; i < 40; i++) { beat_times[nb_true++] = t_acc; t_acc += synth_ibi(i) / 1000.0f; }
    int detected = 0; double ibi_sum = 0.0; int ibi_n = 0;
    unsigned seed = 7;
    for (int chunk = 0; chunk < 45; chunk++) {
        float x[FS];
        for (int i = 0; i < FS; i++) {
            float t = (float)(chunk * FS + i) / FS;
            float v = 5.0f * noise1(&seed);
            for (int b = 0; b < nb_true; b++) {
                float dt = t - beat_times[b];
                if (dt >= 0.0f && dt < 0.8f) v += 1000.0f * pulse_wave(dt);
            }
            x[i] = v;
        }
        beat_t out[8];
        size_t got = beat_process(&bd, x, FS, (uint64_t)chunk * 1000000u,
                                  out, 8);
        detected += (int)got;
        for (size_t k = 0; k < got; k++)
            if (out[k].ibi_ms) { ibi_sum += out[k].ibi_ms; ibi_n++; }
    }
    CHECK(detected >= 38 && detected <= 42,
          "beat detect: %d beats (true 40)", detected);
    CHECK(ibi_n > 0 && fabs(ibi_sum / ibi_n - 1000.0) < 40.0,
          "beat mean IBI %.0f ms (true ~1000)", ibi_sum / (ibi_n ? ibi_n : 1));

    /* HRV from known IBIs: RMSSD within 10%. */
    double diff_sq = 0.0;
    for (int i = 1; i < 80; i++) {
        double d = synth_ibi(i) - synth_ibi(i - 1);
        diff_sq += d * d;
    }
    double true_rmssd = sqrt(diff_sq / 79.0);
    hrv_t h; hrv_init(&h, 60);
    uint64_t t_us = 1000000;
    for (int i = 0; i < 80; i++) {
        beat_t b = { t_us, (uint16_t)(synth_ibi(i) + 0.5f), 90 };
        hrv_add_beat(&h, &b, true);
        t_us += (uint64_t)synth_ibi(i) * 1000u;
    }
    hrv_window_t w;
    int rc = hrv_compute(&h, &w);
    CHECK(rc == 0 && fabs(w.rmssd_ms - true_rmssd) <= 0.10 * true_rmssd,
          "HRV RMSSD %u ms (true %.1f, within 10%%), SDNN %u, pNN50 %u, "
          "meanHR %u, valid %u%%",
          w.rmssd_ms, true_rmssd, w.sdnn_ms, w.pnn50, w.mean_hr,
          w.valid_pct);

    /* Artefact correction: 4% ectopic-like IBIs must not wreck RMSSD. */
    hrv_init(&h, 60);
    t_us = 1000000;
    for (int i = 0; i < 80; i++) {
        float ibi = synth_ibi(i);
        if (i % 25 == 12) ibi *= 0.6f;
        beat_t b = { t_us, (uint16_t)(ibi + 0.5f), 90 };
        hrv_add_beat(&h, &b, true);
        t_us += (uint64_t)ibi * 1000u;
    }
    rc = hrv_compute(&h, &w);
    CHECK(rc == 0 && fabs(w.rmssd_ms - true_rmssd) <= 0.15 * true_rmssd,
          "HRV artefact-corrected RMSSD %u ms (true %.1f)",
          w.rmssd_ms, true_rmssd);

    /* 90% valid gate: 25% motion-invalid beats => no metric. */
    hrv_init(&h, 60);
    t_us = 1000000;
    for (int i = 0; i < 80; i++) {
        beat_t b = { t_us, (uint16_t)(synth_ibi(i) + 0.5f), 90 };
        hrv_add_beat(&h, &b, (i % 4) != 0);
        t_us += (uint64_t)synth_ibi(i) * 1000u;
    }
    rc = hrv_compute(&h, &w);
    CHECK(rc != 0 && w.valid_pct < 90,
          "HRV 90%% gate: rc=%d valid=%u%% (refused)", rc, w.valid_pct);
}

static void test_spo2(void)
{
    /* R = 0.5 => 110 - 25*0.5 = 97.5; R = 0.8 => 90. */
    const float ratios[2] = { 0.5f, 0.8f };
    const float expect[2] = { 97.5f, 90.0f };
    for (int k = 0; k < 2; k++) {
        spo2_t s; spo2_init(&s, NULL, FS);
        spo2_result_t out; int rc = -1;
        for (int chunk = 0; chunk < 6 && rc != 0; chunk++) {
            float red[FS], ir[FS];
            for (int i = 0; i < FS; i++) {
                float ph = 2.0f * ALG_PI * 1.2f * (chunk * FS + i) / FS;
                ir[i] = 1000.0f * sinf(ph);
                red[i] = 1000.0f * ratios[k] * sinf(ph);
            }
            rc = spo2_process(&s, red, ir, 200000.0f, 200000.0f, FS,
                              25.0f, &out);
        }
        CHECK(rc == 0 && fabsf(out.spo2 - expect[k]) <= 1.5f,
              "SpO2 R=%.1f: %u%% (expect ~%.1f, PI %.1f%%, quality %u)",
              ratios[k], out.spo2, expect[k], out.pi_x10 / 10.0f,
              out.quality);
    }
    /* Low perfusion rejected. */
    spo2_t s; spo2_init(&s, NULL, FS);
    float red[5 * FS], ir[5 * FS];
    for (int i = 0; i < 5 * FS; i++) { red[i] = 1.0f; ir[i] = 1.0f; }
    spo2_result_t out;
    int rc = spo2_process(&s, red, ir, 200000.0f, 200000.0f, 5 * FS,
                          25.0f, &out);
    CHECK(rc != 0, "SpO2 low-perfusion rejected rc=%d", rc);
}

static void test_resp(void)
{
    resp_t r; resp_init(&r, FS);
    resp_result_t out; int rc = -1;
    float next_beat = 0.5f;
    for (int chunk = 0; chunk < 90; chunk++) {
        float x[FS];
        for (int i = 0; i < FS; i++) {
            float t = (float)(chunk * FS + i) / FS;
            float env = 1.0f + 0.4f * sinf(2.0f * ALG_PI * 14.0f / 60.0f * t);
            x[i] = env * 1000.0f * sinf(2.0f * ALG_PI * 1.1f * t);
        }
        beat_t beats[4]; size_t nb = 0;
        while (next_beat < (float)(chunk + 1) && nb < 4) {
            float ibi = 909.0f + 40.0f * sinf(2.0f * ALG_PI * 14.0f / 60.0f *
                                               next_beat);
            beats[nb].t_us = (uint64_t)(next_beat * 1.0e6f);
            beats[nb].ibi_ms = (uint16_t)(ibi + 0.5f);
            beats[nb].conf = 90;
            nb++;
            next_beat += ibi / 1000.0f;
        }
        rc = resp_process(&r, x, FS, beats, nb, &out);
    }
    CHECK(rc == 0 && fabsf(out.resp_x10 / 10.0f - 14.0f) <= 1.0f,
          "resp %.1f/min (true 14, RIAV %.1f RSA %.1f conf %u)",
          out.resp_x10 / 10.0f, r.riav_per_min, r.rsa_per_min, out.conf);
}

static void test_agc(void)
{
    agc_t a; agc_cfg_t cfg = { 0.40f, 0.60f, 2, 4, 1000 };
    agc_init(&a, &cfg);
    /* Plant: dc = 3000 counts per PA code; target PA ~70..105. */
    uint8_t pa = 10, range = 0;
    for (int i = 0; i < 40; i++) {
        agc_cmd_t cmd = agc_update(&a, 3000.0f * pa, false, pa, range, 200);
        pa = cmd.pa; range = cmd.range;
        agc_advance(&a, 1000);
    }
    float frac = 3000.0f * pa / (float)PPG_FULL_SCALE_19BIT;
    CHECK(frac >= 0.40f && frac <= 0.60f,
          "AGC converges from low: pa=%u dc=%.0f%% FS", pa, frac * 100.0f);
    pa = 200;
    agc_init(&a, &cfg);
    for (int i = 0; i < 40; i++) {
        agc_cmd_t cmd = agc_update(&a, 3000.0f * pa, false, pa, range, 200);
        pa = cmd.pa; range = cmd.range;
        agc_advance(&a, 1000);
    }
    frac = 3000.0f * pa / (float)PPG_FULL_SCALE_19BIT;
    CHECK(frac >= 0.40f && frac <= 0.60f,
          "AGC converges from high: pa=%u dc=%.0f%% FS", pa, frac * 100.0f);
    /* Holdoff: immediate re-update holds; ALC overload skips holdoff. */
    agc_init(&a, &cfg);
    agc_cmd_t c1 = agc_update(&a, 0.2f * PPG_FULL_SCALE_19BIT, false,
                              50, 0, 200);
    agc_cmd_t c2 = agc_update(&a, 0.2f * PPG_FULL_SCALE_19BIT, false,
                              c1.pa, 0, 200);
    agc_cmd_t c3 = agc_update(&a, 0.99f * PPG_FULL_SCALE_19BIT, true,
                              c1.pa, 0, 200);
    CHECK(c1.act == AGC_PA_UP && c2.act == AGC_HOLD &&
          c3.act == AGC_PA_DOWN,
          "AGC holdoff + urgent overload: acts %d/%d/%d",
          c1.act, c2.act, c3.act);
}

static fall_state_t run_fall(int scenario)
{
    fall_t f; fall_init(&f);
    fall_state_t st = FALL_IDLE;
    for (int i = 0; i < 600; i++) { /* 6 s at 100 Hz */
        float t = i / 100.0f;
        imu_sample_t s; memset(&s, 0, sizeof(s));
        s.t_us = (uint64_t)i * 10000u;
        s.az = 1000;
        if (scenario == 0) {          /* true fall */
            if (t >= 1.0f && t < 1.35f) s.az = 120;          /* free-fall */
            else if (t >= 1.35f && t < 1.45f) s.az = 4200;   /* impact */
            else if (t >= 1.45f) { s.ax = 300; s.az = 950; } /* still */
        } else if (scenario == 1) {   /* jump: impact, keeps moving */
            if (t >= 1.0f && t < 1.3f) s.az = 150;
            else if (t >= 1.3f && t < 1.4f) s.az = 3800;
            else if (t >= 1.4f)
                s.az = (int16_t)(1000 + 700 * sinf(2.0f * ALG_PI * 2.0f * t));
        } else {                      /* hard sit: impact, no free-fall */
            if (t >= 1.0f && t < 1.1f) s.az = 3400;
        }
        st = fall_push(&f, &s, 1, false);
        if (st == FALL_CONFIRMED) break;
    }
    return st;
}

static void test_fall(void)
{
    CHECK(run_fall(0) == FALL_CONFIRMED, "fall detected (ff->impact->still)");
    CHECK(run_fall(1) != FALL_CONFIRMED, "jump+move not a fall");
    CHECK(run_fall(2) != FALL_CONFIRMED, "hard sit (no free-fall) not a fall");
}

static void test_rest(void)
{
    /* SQI ordering */
    sqi_in_t good = { 2.0f, 0.6f, 0.95f, 0.001f, 1.0f };
    sqi_in_t bad  = { 0.05f, 0.05f, 0.2f, 0.2f, 9.0f };
    uint8_t sg = sqi_compute(&good), sb = sqi_compute(&bad);
    CHECK(sg > 75 && sb < 35 && sqi_hr_publishable(sg, 50) &&
          !sqi_hr_publishable(sb, 50),
          "SQI good=%u bad=%u", sg, sb);

    /* Sleep epoch: still+low HR -> onset; active -> offset */
    sleep_epoch_t sl; band_cfg_t bc = { 16.0f, 55, 10 };
    sleep_epoch_init(&sl, &bc);
    sleep_decision_t d = SL_AWAKE;
    for (int i = 0; i < 30; i++) {
        epoch_feat_t e = { 10, 54, 60, 140, 1, 99 };
        d = sleep_epoch_push(&sl, &e);
    }
    CHECK(d == SL_ASLEEP || d == SL_ONSET,
          "sleep still epochs -> asleep (d=%d score=%.2f)", d, sl.last_score);
    for (int i = 0; i < 20; i++) {
        epoch_feat_t e = { 3000, 85, 20, 180, 1, 10 };
        d = sleep_epoch_push(&sl, &e);
    }
    CHECK(d == SL_AWAKE || d == SL_OFFSET,
          "sleep active epochs -> awake (d=%d score=%.2f)", d, sl.last_score);

    /* Kcal / VO2 sanity */
    user_profile_t u = { 35, 1, 175, 75.0f, 58, 185 };
    float bmr = kcal_bmr_per_day(&u);
    float rest = kcal_per_min(&u, 58, true, ACT_STILL, 0);
    float run = kcal_per_min(&u, 160, true, ACT_RUN, 175);
    CHECK(bmr > 1500 && bmr < 2000 && rest > 0.8f && rest < 2.0f &&
          run > 8.0f && run < 20.0f,
          "kcal BMR %.0f rest %.2f/min run %.2f/min", bmr, rest, run);
    float vo2_walk = vo2_estimate(&u, 58, 185, 1.67f, 105);
    float vo2_ratio = vo2_estimate(&u, 58, 185, 0, 0);
    CHECK(vo2_walk > 30 && vo2_walk < 60 && vo2_ratio > 30 &&
          vo2_ratio < 60,
          "VO2max walk %.1f ratio %.1f mL/kg/min", vo2_walk, vo2_ratio);

    /* alg_common: ring + resample + biquad smoke */
    float storage[8]; ring_f32_t ring; ring_init(&ring, storage, 8);
    float in[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }, out4[4];
    ring_push(&ring, in, 10);
    size_t got = ring_copy_latest(&ring, out4, 4);
    CHECK(got == 4 && out4[0] == 6 && out4[3] == 9, "ring latest 6..9");
    uint64_t tin[3] = { 0, 1000000, 2000000 };
    float xin[3] = { 0, 10, 20 }, rout[5];
    resample_linear(tin, xin, 3, 0, 2.0f, rout, 5);
    CHECK(fabsf(rout[1] - 5.0f) < 0.01f && fabsf(rout[3] - 15.0f) < 0.01f,
          "resample_linear midpoint %.1f/%.1f", rout[1], rout[3]);
    biquad_t bq;
    CHECK(biquad_design_butter_bp(&bq, 100, 0.5f, 5.0f, 4) == 0 &&
          bq.nsec == 4, "biquad BP order4 sections=%u", bq.nsec);
}

int main(void)
{
    test_hr();
    test_slew();
    test_motion_cancel();
    test_beat_hrv();
    test_spo2();
    test_resp();
    test_agc();
    test_fall();
    test_rest();
    printf(failures ? "\n%d FAILURES\n" : "\nALL PASS\n", failures);
    return failures ? 1 : 0;
}
