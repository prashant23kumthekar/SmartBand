/* alg_hr_track: spectral HR estimation + tracking (plan 5.3, 24.4).
 * Goertzel bank over the Hann-windowed cleaned PPG (as in
 * algorithms/src/hr/hr_v0.c, MCU-friendly FFT substitute), candidate
 * scoring with cadence-coincidence penalty (accel peak and harmonics)
 * and a continuity prior, alpha-beta tracking with a hard slew clamp
 * (default 3 bpm/s). Runs on the fused dual-PD signal in Rev B. */
#ifndef ALG_HR_TRACK_H
#define ALG_HR_TRACK_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float fs;             /* PPG sample rate, Hz */
    uint16_t win_s;       /* analysis window, s (8) */
    uint16_t nfft;        /* retained for plan compatibility; Goertzel
                             bank is used instead of an FFT */
    float min_bpm, max_bpm;      /* search range (40, 200) */
    float max_slew_bpm_s;        /* output slew clamp (3) */
    float hop_s;                 /* seconds between updates (1) */
} hr_cfg_t;

typedef struct {
    hr_cfg_t cfg;
    float track_bpm;    /* tracked HR estimate */
    float slope_bpm_s;  /* tracked slope */
    float beat_hr_bpm;  /* time-domain HR from alg_beat, 0 = unknown */
    float cadence_spm;  /* last detected accel cadence, 0 = none */
    float last_prominence;
    bool initialized;
} hr_track_t;

int  hr_track_init(hr_track_t *h, const hr_cfg_t *c);
void hr_track_reset(hr_track_t *h);
/* Optional time-domain HR (from beat IBIs) for the agreement term. */
void hr_track_set_beat_hr(hr_track_t *h, float beat_hr_bpm);
/* One update per hop over a win_s*fs window of cleaned PPG and the
 * matching accel magnitude (mg; may be NULL). Outputs tracked HR,
 * spectral prominence 0..1 (power near peak / total in-band) and
 * agreement with time-domain HR 0..1 (0.5 neutral if unknown).
 * Returns BAND_OK, or BAND_EAGAIN when coasting on the prediction
 * because no candidate was prominent enough. */
int hr_track_update(hr_track_t *h, const float *ppg_win,
                    const float *acc_mag_win, size_t n,
                    float *hr_bpm, float *spec_prominence,
                    float *agree_with_time_domain);

#ifdef __cplusplus
}
#endif
#endif
