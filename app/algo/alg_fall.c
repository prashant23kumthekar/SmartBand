#include "alg_fall.h"
#include <math.h>
#include <string.h>

#define FF_THRESH_MG      400.0f
#define FF_MIN_US         80000u    /* 80 ms sustained low-g */
#define IMPACT_THRESH_MG  3000.0f
#define FF_TO_IMPACT_US   1000000u  /* impact within 1.0 s of free-fall */
#define INACTIVE_US       1500000u  /* 1.5 s post-impact inactivity */
#define ACTIVE_VAR_MG2    40000.0   /* mag variance => wearer moving */

int fall_init(fall_t *f)
{
    if (!f) return BAND_EINVAL;
    memset(f, 0, sizeof(*f));
    f->state = FALL_IDLE;
    return BAND_OK;
}

void fall_reset(fall_t *f)
{
    (void)fall_init(f);
}

static float mag_mg(const imu_sample_t *s)
{
    float x = s->ax, y = s->ay, z = s->az;
    return sqrtf(x * x + y * y + z * z);
}

fall_state_t fall_push(fall_t *f, const imu_sample_t *s, size_t n,
                       bool hw_freefall_flag)
{
    if (!f || !s) return FALL_IDLE;
    for (size_t i = 0; i < n; i++) {
        uint64_t t = s[i].t_us;
        uint64_t dt = (f->last_t_us && t > f->last_t_us)
                    ? t - f->last_t_us : 10000u; /* assume 100 Hz */
        f->last_t_us = t;
        float mag = mag_mg(&s[i]);
        switch (f->state) {
        case FALL_IDLE:
            if (mag < FF_THRESH_MG) {
                f->ff_run_us += dt;
                if (f->ff_run_us >= FF_MIN_US || hw_freefall_flag) {
                    f->state = FALL_FREEFALL;
                    f->t_ff_us = t;
                    f->peak_mg = mag;
                }
            } else {
                f->ff_run_us = 0;
                if (hw_freefall_flag) {
                    f->state = FALL_FREEFALL;
                    f->t_ff_us = t;
                    f->peak_mg = mag;
                }
            }
            break;
        case FALL_FREEFALL:
            if (mag > f->peak_mg) f->peak_mg = mag;
            if (mag > IMPACT_THRESH_MG) {
                f->state = FALL_IMPACT;
                f->t_imp_us = t;
            } else if (t - f->t_ff_us > FF_TO_IMPACT_US) {
                f->state = FALL_IDLE; /* caught themselves / sat down */
                f->ff_run_us = 0;
            }
            break;
        case FALL_IMPACT:
            /* Brief settle, then judge inactivity. */
            f->state = FALL_INACTIVE_CHECK;
            f->acc_mean = mag;
            f->acc_var = 0.0;
            f->acc_n = 1;
            break;
        case FALL_INACTIVE_CHECK: {
            if (mag > 2000.0f) { /* impact tail: restart stats */
                f->acc_n = 0; f->acc_var = 0.0f; f->acc_mean = mag;
                break;
            }
            f->acc_n++;
            double delta = (double)mag - f->acc_mean;
            f->acc_mean += (float)(delta / f->acc_n);
            f->acc_var += delta * ((double)mag - f->acc_mean);
            double var = f->acc_n > 1 ? f->acc_var / (f->acc_n - 1) : 0.0;
            if (var > ACTIVE_VAR_MG2 && t - f->t_imp_us > 300000u) {
                f->state = FALL_IDLE; /* moving again: not a fall */
                f->ff_run_us = 0;
            } else if (t - f->t_imp_us >= INACTIVE_US) {
                f->state = (var <= ACTIVE_VAR_MG2) ? FALL_CONFIRMED
                                                   : FALL_IDLE;
                f->ff_run_us = 0;
            }
            break;
        }
        case FALL_CONFIRMED:
            break; /* latched until fall_reset (service prompts user) */
        }
    }
    return f->state;
}
