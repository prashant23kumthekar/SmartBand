/* alg_spo2: reflective wrist SpO2, ratio-of-ratios (plan 5.5, 24.8,
 * 30.12, Rev B 36.1: ratio per photodiode, quality-weighted combine).
 * R = (AC_red/DC_red) / (AC_ir/DC_ir), mapped through the calibrated
 * polynomial SpO2 = a + b*R + c*R^2 (placeholder 110 - 25R until a
 * desaturation study fits real coefficients), plus red-LED wavelength
 * temperature correction. Report only at high SQI / low motion;
 * overnight use 5-minute medians, not single values. */
#ifndef ALG_SPO2_H
#define ALG_SPO2_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float a, b, c;          /* calibration polynomial (from store_cal) */
    float temp_coef_per_c;  /* SpO2 points per degC of LED temp above 25 */
    float min_pi_pct;       /* reject below this perfusion index */
} spo2_cal_t;

typedef struct {
    spo2_cal_t cal;
    float fs;
    double acc_r, acc_i;    /* sum of squared AC, red / IR */
    double acc_dc_r, acc_dc_i;
    uint32_t n_acc;
    float hist[5];          /* recent results for median smoothing */
    uint8_t hist_n;
    float last_ratio;
} spo2_t;

/* cal may be NULL for the placeholder 110 - 25R mapping. */
int  spo2_init(spo2_t *s, const spo2_cal_t *cal, float fs);
void spo2_reset(spo2_t *s);
/* Feed band-passed red/IR AC samples with their current DC levels.
 * Accumulates until 4 s collected: BAND_EAGAIN while collecting,
 * BAND_EIO on low perfusion, BAND_ERANGE(-34) on an implausible ratio,
 * BAND_OK with a median-smoothed result in out (pr left 0 for the
 * service to fill from HR). led_temp_c = die temp + current/duty rise. */
int  spo2_process(spo2_t *s, const float *red_ac, const float *ir_ac,
                  float red_dc, float ir_dc, size_t n,
                  float led_temp_c, spo2_result_t *out);
/* Pure mapping helpers (also used for the dual-PD combine). */
float spo2_from_ratio(const spo2_cal_t *cal, float ratio, float led_temp_c);
uint8_t spo2_combine_pd(const spo2_result_t *pd1, const spo2_result_t *pd2,
                        spo2_result_t *out); /* quality-weighted mean */

#ifdef __cplusplus
}
#endif
#endif
