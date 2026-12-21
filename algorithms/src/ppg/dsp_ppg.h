/* dsp_ppg: PPG conditioning, Rev B v0.6 §5.2.
 * One context per channel (PD x exposure). Pure C99, caller-owned
 * state, no allocation. Raw 19-bit counts in; band-passed signal,
 * running DC and perfusion index out. FLAG_GAP/FLAG_AGC_TRANSIENT
 * samples are bridged by interpolation up to 200 ms; longer gaps
 * reset filter state and report pi_pct = 0 (publish invalid, never
 * a guessed number). */
#ifndef DSP_PPG_H
#define DSP_PPG_H
#include <stddef.h>
#include <stdint.h>

typedef struct { float fs; float hp_fc; float bp_lo, bp_hi; } dsp_ppg_cfg_t;

typedef struct {
    float fs, alpha_dc, alpha_hp;
    float dc, hp_y, hp_x_prev, last_good;
    float ac_rms;
    unsigned gap_len;
    int primed;
} dsp_ppg_t;

int    dsp_ppg_init(dsp_ppg_t *d, const dsp_ppg_cfg_t *c); /* 0 or -22 */
void   dsp_ppg_reset(dsp_ppg_t *d);
size_t dsp_ppg_push(dsp_ppg_t *d, const uint32_t *raw, const uint8_t *flags,
                    size_t n, float *filt, float *dc, float *pi_pct);
#endif
