/* dsp_ppg: per-channel PPG conditioning (plan 5.3, 24.2, Rev B 36.1).
 * One context per photodiode/exposure. Raw 19-bit counts in
 * (full scale 524288); DC-removed, band-passed signal, running DC and
 * perfusion index out. */
#ifndef DSP_PPG_H
#define DSP_PPG_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

#ifndef FLAG_PF /* picket-fence substituted sample (Rev B 36.1) */
#define FLAG_PF (1u << 5)
#endif
#define DSP_PPG_CLIP_FRAC 0.98f /* clip detection at 98% of full scale */

typedef struct {
    float fs;           /* sample rate, Hz (50 P1/P3, 100 active) */
    float hp_fc;        /* DC tracker corner, Hz (0.3) */
    float bp_lo, bp_hi; /* band-pass corners, Hz (0.5, 5) */
    uint8_t order;      /* Butterworth order per edge: 2 or 4 */
} dsp_ppg_cfg_t;

typedef struct {
    dsp_ppg_cfg_t cfg;
    biquad_t bp;
    float dc;          /* running DC estimate, counts */
    float ac_env;      /* mean |AC| envelope, counts */
    float alpha_dc, alpha_ac;
    float last_good;   /* last unflagged raw value, for gap bridging */
    uint16_t gap_len;  /* consecutive flagged samples */
    uint32_t n_clip;   /* samples at/above clip threshold (quality) */
    uint32_t n_pf;     /* picket-fence samples seen (quality) */
    bool primed;
} dsp_ppg_t;

int  dsp_ppg_init(dsp_ppg_t *d, const dsp_ppg_cfg_t *c);
void dsp_ppg_reset(dsp_ppg_t *d);
/* Process n raw samples. flags may be NULL. filt/dc/pi_pct arrays of n,
 * any may be NULL. FLAG_GAP/FLAG_AGC_TRANSIENT samples are bridged by
 * holding the last good value for up to 200 ms; a longer gap resets the
 * filter state and reports pi_pct = 0 until good samples resume.
 * Returns n. */
size_t dsp_ppg_push(dsp_ppg_t *d, const uint32_t *raw, const uint8_t *flags,
                    size_t n, float *filt, float *dc, float *pi_pct);

#ifdef __cplusplus
}
#endif
#endif
