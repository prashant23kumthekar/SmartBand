/* alg_sqi: signal-quality index 0..100 (plan 5.3, 24.5, Rev B 36.1).
 * Weighted combination of perfusion index, spectral purity
 * (prominence), FFT-vs-beat HR agreement, motion energy, and (Rev B)
 * PD1-vs-PD2 HR agreement. HR is published only above threshold. */
#ifndef ALG_SQI_H
#define ALG_SQI_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float pi_pct;          /* perfusion index, % */
    float spec_prominence; /* 0..1, from alg_hr_track */
    float hr_agree;        /* 0..1; < 0 = unknown (term excluded) */
    float motion_energy;   /* g^2, from dsp_motion_cancel */
    float pd_agree_bpm;    /* |HR_PD1 - HR_PD2|; < 0 = unknown */
} sqi_in_t;

uint8_t sqi_compute(const sqi_in_t *in); /* 0..100 */
bool    sqi_hr_publishable(uint8_t sqi, uint8_t thr);

#ifdef __cplusplus
}
#endif
#endif
