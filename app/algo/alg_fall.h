/* alg_fall: fall-detection FSM (plan 5.6, 24.9, 30.16).
 * free-fall (mag < 400 mg sustained, or HW flag) -> impact
 * (> 3000 mg within 1 s) -> post-impact inactivity (1.5 s) ->
 * FALL_CONFIRMED (service prompts "Are you OK?" before alerting).
 * Thresholds are starting values to tune on fall/ADL data. Accel in
 * mg; sample timing from imu_sample_t.t_us. */
#ifndef ALG_FALL_H
#define ALG_FALL_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { FALL_IDLE, FALL_FREEFALL, FALL_IMPACT,
               FALL_INACTIVE_CHECK, FALL_CONFIRMED } fall_state_t;

typedef struct {
    fall_state_t state;
    uint64_t t_ff_us;     /* free-fall start */
    uint64_t t_imp_us;    /* impact time */
    uint64_t ff_run_us;   /* sustained low-g duration */
    uint64_t last_t_us;
    float peak_mg;
    double acc_var;       /* running variance accumulator (check phase) */
    float acc_mean;
    uint32_t acc_n;
} fall_t;

int           fall_init(fall_t *f);
void          fall_reset(fall_t *f);
/* Feed n IMU samples; returns state after the last sample. The FSM
 * keeps its position between calls. hw_freefall_flag is the LSM6DSO
 * embedded free-fall event, if the service latched one. */
fall_state_t  fall_push(fall_t *f, const imu_sample_t *s, size_t n,
                        bool hw_freefall_flag);

#ifdef __cplusplus
}
#endif
#endif
