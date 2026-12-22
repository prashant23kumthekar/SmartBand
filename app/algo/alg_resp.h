/* alg_resp: respiration rate from PPG modulations (plan 5.5, 24.8,
 * 30.11). Fuses amplitude modulation (RIAV: pulse-envelope spectrum)
 * with frequency modulation (RSA: IBI-series spectrum) in 0.1-0.5 Hz,
 * weighted by spectral purity; agreement is the confidence. Sleep and
 * rest only. Cf. algorithms/python/resp_rhr_algos.py. */
#ifndef ALG_RESP_H
#define ALG_RESP_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

#define RESP_BUF 480 /* 4 Hz x 120 s modulation series */

typedef struct {
    float fs;                    /* PPG sample rate, Hz */
    float env_lp;                /* envelope low-pass state */
    float env_series[RESP_BUF];  /* RIAV at 4 Hz */
    uint16_t env_n;
    float decim_acc;
    uint16_t decim_cnt;
    float ibi_series[RESP_BUF];  /* RSA: IBIs resampled at 4 Hz */
    uint16_t ibi_n;
    uint64_t ibi_t0_us;          /* time of ibi_series[0] */
    float last_ibi_ms;
    float riav_per_min, rsa_per_min; /* last per-modulation estimates */
} resp_t;

int resp_init(resp_t *r, float fs);
void resp_reset(resp_t *r);
/* Feed filtered PPG (n samples) and any beats detected in the same
 * interval. Returns BAND_EAGAIN until >= 30 s of modulation data,
 * then BAND_OK with resp_x10 (breaths/min x10) and conf 0..100.
 * Call repeatedly; series are rolling (oldest dropped past 120 s). */
int resp_process(resp_t *r, const float *ppg_filt, size_t n,
                 const beat_t *beats, size_t nb, resp_result_t *out);

#ifdef __cplusplus
}
#endif
#endif
