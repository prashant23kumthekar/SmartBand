#include "alg_spo2.h"
#include <math.h>
#include <string.h>

#define BAND_ERANGE_LOCAL (-34)

int spo2_init(spo2_t *s, const spo2_cal_t *cal, float fs)
{
    if (!s || fs <= 0.0f) return BAND_EINVAL;
    memset(s, 0, sizeof(*s));
    if (cal) s->cal = *cal;
    else {
        s->cal.a = 110.0f; s->cal.b = -25.0f; s->cal.c = 0.0f;
        s->cal.temp_coef_per_c = 0.0f; s->cal.min_pi_pct = 0.1f;
    }
    s->fs = fs;
    return BAND_OK;
}

void spo2_reset(spo2_t *s)
{
    if (!s) return;
    spo2_cal_t cal = s->cal;
    float fs = s->fs;
    (void)spo2_init(s, &cal, fs);
}

float spo2_from_ratio(const spo2_cal_t *cal, float ratio, float led_temp_c)
{
    float a = cal ? cal->a : 110.0f;
    float b = cal ? cal->b : -25.0f;
    float c = cal ? cal->c : 0.0f;
    float tc = cal ? cal->temp_coef_per_c : 0.0f;
    float v = a + b * ratio + c * ratio * ratio + tc * (led_temp_c - 25.0f);
    return alg_clampf(v, 70.0f, 100.0f);
}

int spo2_process(spo2_t *s, const float *red_ac, const float *ir_ac,
                 float red_dc, float ir_dc, size_t n,
                 float led_temp_c, spo2_result_t *out)
{
    if (!s || !red_ac || !ir_ac || !out) return BAND_EINVAL;
    for (size_t i = 0; i < n; i++) {
        s->acc_r += (double)red_ac[i] * red_ac[i];
        s->acc_i += (double)ir_ac[i] * ir_ac[i];
    }
    s->acc_dc_r += (double)red_dc * (double)n;
    s->acc_dc_i += (double)ir_dc * (double)n;
    s->n_acc += (uint32_t)n;
    if (s->n_acc < (uint32_t)(4.0f * s->fs)) return BAND_EAGAIN;

    double dc_r = s->acc_dc_r / s->n_acc;
    double dc_i = s->acc_dc_i / s->n_acc;
    double rms_r = sqrt(s->acc_r / s->n_acc);
    double rms_i = sqrt(s->acc_i / s->n_acc);
    s->acc_r = s->acc_i = s->acc_dc_r = s->acc_dc_i = 0.0;
    s->n_acc = 0;
    if (dc_r < 1.0 || dc_i < 1.0) return BAND_EIO;
    /* PI from IR channel: peak approx = rms * sqrt(2) for a sine-like
     * pulse; use rms directly as a conservative perfusion proxy. */
    float pi_pct = (float)(100.0 * 1.4142 * rms_i / dc_i);
    if (pi_pct < s->cal.min_pi_pct) return BAND_EIO;
    float ratio = (float)((rms_r / dc_r) / (rms_i / dc_i));
    s->last_ratio = ratio;
    if (ratio < 0.3f || ratio > 1.6f) return BAND_ERANGE_LOCAL;
    float value = spo2_from_ratio(&s->cal, ratio, led_temp_c);
    if (s->hist_n < 5) s->hist[s->hist_n++] = value;
    else {
        memmove(&s->hist[0], &s->hist[1], 4 * sizeof(float));
        s->hist[4] = value;
    }
    float scratch[5];
    float med = alg_median(scratch, s->hist, s->hist_n);
    memset(out, 0, sizeof(*out));
    out->spo2 = (uint8_t)(med + 0.5f);
    out->pi_x10 = (uint8_t)alg_clampf(pi_pct * 10.0f, 0.0f, 255.0f);
    out->quality = (uint8_t)alg_clampf(30.0f + 35.0f * pi_pct, 0.0f, 100.0f);
    return BAND_OK;
}

uint8_t spo2_combine_pd(const spo2_result_t *pd1, const spo2_result_t *pd2,
                        spo2_result_t *out)
{
    if (!out || (!pd1 && !pd2)) return 0;
    if (!pd1 || pd1->quality == 0) { *out = *pd2; return out->quality; }
    if (!pd2 || pd2->quality == 0) { *out = *pd1; return out->quality; }
    float w1 = pd1->quality, w2 = pd2->quality;
    memset(out, 0, sizeof(*out));
    out->spo2 = (uint8_t)((pd1->spo2 * w1 + pd2->spo2 * w2) / (w1 + w2) +
                          0.5f);
    out->pi_x10 = pd1->pi_x10 > pd2->pi_x10 ? pd1->pi_x10 : pd2->pi_x10;
    out->quality = (uint8_t)((w1 + w2) * 0.5f +
                             (fabsf((float)pd1->spo2 - pd2->spo2) <= 2.0f
                                  ? 10.0f : -15.0f));
    if (out->quality > 100) out->quality = 100;
    return out->quality;
}
