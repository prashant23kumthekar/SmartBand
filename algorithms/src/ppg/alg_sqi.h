/* alg_sqi: signal quality index, Rev B v0.6 §5.5.
 * Combines perfusion index, spectral prominence, FFT-vs-beat HR
 * agreement, motion energy and dual-PD agreement. HR is published
 * only above SQI_PUBLISH_MIN; below it, publish invalid. */
#ifndef ALG_SQI_H
#define ALG_SQI_H
#include <stdint.h>

#define SQI_PUBLISH_MIN 40 /* 0..100; tune on replay/Phase 0 data */

typedef struct {
    float pi_pct;            /* perfusion index, % */
    float spec_prominence;   /* 0..1 */
    float hr_fft_bpm, hr_beat_bpm; /* beat <=0 if unavailable */
    float motion_energy;     /* mean sq accel, gravity removed */
    float pd_agree_bpm;      /* |HR_PD1 - HR_PD2|, <0 if single PD */
    uint8_t flags;           /* FLAG_* from batch */
} sqi_in_t;

uint8_t sqi_compute(const sqi_in_t *in); /* 0..100 */
#endif
