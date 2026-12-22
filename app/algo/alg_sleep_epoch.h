/* alg_sleep_epoch: 30 s epoch wake/sleep scoring (plan 5.6, 24.9,
 * 30.13). Cole-Kripke weighted activity kernel (offsets -4..+2, so
 * the decision lags 2 epochs = 1 min) plus an HR prior, with
 * onset/offset hysteresis: flip_epochs consecutive disagreeing epochs
 * are required before the state flips. Stage classification
 * (light/deep/REM) lives in the app, not here. */
#ifndef ALG_SLEEP_EPOCH_H
#define ALG_SLEEP_EPOCH_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t act_count;  /* activity counts this epoch (see act_scale) */
    uint8_t hr_mean;     /* bpm, 0 = unknown */
    uint8_t rmssd;       /* ms, 0 = unknown */
    uint16_t resp_x10;   /* breaths/min x10, 0 = unknown */
    uint8_t wear;        /* 0/1 worn */
    uint8_t still_pct;   /* % of epoch still */
} epoch_feat_t;

typedef enum { SL_AWAKE, SL_ASLEEP, SL_ONSET, SL_OFFSET } sleep_decision_t;

typedef struct {
    band_cfg_t cfg;
    float act_hist[7];   /* Cole-Kripke window, oldest first */
    uint8_t hist_n;
    bool asleep;
    uint8_t disagree_run;
    float last_score;    /* CK D score of last scored epoch (<1 sleep) */
} sleep_epoch_t;

/* cfg may be NULL for defaults (act_scale 16, no HR prior, flip 10). */
int sleep_epoch_init(sleep_epoch_t *s, const band_cfg_t *c);
void sleep_epoch_reset(sleep_epoch_t *s);
/* Push one 30 s epoch; returns the (lagged) state, SL_ONSET/SL_OFFSET
 * on the epoch where hysteresis flips the state. */
sleep_decision_t sleep_epoch_push(sleep_epoch_t *s, const epoch_feat_t *f);

#ifdef __cplusplus
}
#endif
#endif
