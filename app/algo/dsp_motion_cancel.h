/* dsp_motion_cancel: NLMS adaptive motion-artefact cancellation
 * (plan 5.3, 24.3, Rev B 36.1). References: accel x/y/z + magnitude,
 * plus an optional fifth reference (high-passed PD1-PD2 difference).
 * Accel inputs in mg, resampled to the PPG time base by the caller. */
#ifndef DSP_MOTION_CANCEL_H
#define DSP_MOTION_CANCEL_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

#define DSP_MC_MAX_TAPS 32
#define DSP_MC_MAX_REF  5

typedef struct {
    uint8_t taps; /* 16..32 delay elements per reference */
    float mu;     /* NLMS step size; small (0.02-0.05) because the
                             pulse itself is in the error signal */
    float fs;     /* sample rate, Hz */
    float eps;    /* NLMS regularisation (1e-3 typical) */
} dsp_mc_cfg_t;

typedef struct {
    dsp_mc_cfg_t cfg;
    float w[DSP_MC_MAX_REF * DSP_MC_MAX_TAPS];
    float u[DSP_MC_MAX_REF * DSP_MC_MAX_TAPS]; /* delay lines, newest first */
    float grav[3];      /* gravity trackers, mg */
    bool frozen;        /* manual freeze (dsp_mc_freeze) */
    bool primed;
    float motion_energy; /* last block mean-square HP accel, g^2 */
} dsp_mc_t;

int  dsp_mc_init(dsp_mc_t *m, const dsp_mc_cfg_t *c);
void dsp_mc_reset(dsp_mc_t *m);
void dsp_mc_freeze(dsp_mc_t *m, bool freeze); /* hold weights (SQI high) */
/* Clean n PPG samples. motion_energy (may be NULL) receives the block
 * mean-square gravity-removed accel in g^2, for SQI/HRV gating.
 * Adaptation also auto-freezes when motion energy is negligible, so
 * the filter cannot wander onto the pulse itself at rest. */
size_t dsp_mc_process(dsp_mc_t *m, const float *ppg, const float *ax,
                      const float *ay, const float *az, size_t n,
                      float *out, float *motion_energy);
/* Rev B form with optional fifth reference (ref_extra may be NULL). */
size_t dsp_mc_process_ex(dsp_mc_t *m, const float *ppg, const float *ax,
                         const float *ay, const float *az,
                         const float *ref_extra, size_t n,
                         float *out, float *motion_energy);

#ifdef __cplusplus
}
#endif
#endif
