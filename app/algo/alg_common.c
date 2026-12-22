#include "alg_common.h"
#include <math.h>
#include <string.h>

float alg_mean(const float *x, size_t n)
{
    if (!x || n == 0) return 0.0f;
    double s = 0.0;
    for (size_t i = 0; i < n; i++) s += x[i];
    return (float)(s / (double)n);
}

float alg_rms(const float *x, size_t n)
{
    if (!x || n == 0) return 0.0f;
    double s = 0.0;
    for (size_t i = 0; i < n; i++) s += (double)x[i] * x[i];
    return (float)sqrt(s / (double)n);
}

float alg_median(float *scratch, const float *x, size_t n)
{
    if (!scratch || !x || n == 0) return 0.0f;
    memcpy(scratch, x, n * sizeof(float));
    for (size_t i = 1; i < n; i++) {           /* insertion sort: n small */
        float v = scratch[i];
        size_t j = i;
        while (j > 0 && scratch[j - 1] > v) { scratch[j] = scratch[j - 1]; j--; }
        scratch[j] = v;
    }
    return (n & 1u) ? scratch[n / 2]
                    : 0.5f * (scratch[n / 2 - 1] + scratch[n / 2]);
}

float alg_parabolic_shift(float a, float b, float c)
{
    float denom = a - 2.0f * b + c;
    if (fabsf(denom) < 1e-20f) return 0.0f;
    return alg_clampf(0.5f * (a - c) / denom, -1.0f, 1.0f);
}

float alg_goertzel_power(const float *x, size_t n, float fs, float freq_hz)
{
    if (!x || n < 4 || fs <= 0.0f) return 0.0f;
    float w = 2.0f * ALG_PI * freq_hz / fs;
    float coeff = 2.0f * cosf(w);
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;
    float mean = alg_mean(x, n);
    for (size_t i = 0; i < n; i++) {
        float hann = 0.5f - 0.5f * cosf(2.0f * ALG_PI * (float)i /
                                         (float)(n - 1));
        s0 = (x[i] - mean) * hann + coeff * s1 - s2;
        s2 = s1; s1 = s0;
    }
    float p = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    return p > 0.0f ? p : 0.0f;
}

void ring_init(ring_f32_t *r, float *storage, uint16_t cap)
{
    if (!r) return;
    r->buf = storage; r->cap = cap; r->head = 0; r->count = 0;
}

void ring_push(ring_f32_t *r, const float *x, size_t n)
{
    if (!r || !r->buf || !x || r->cap == 0) return;
    for (size_t i = 0; i < n; i++) {
        r->buf[r->head] = x[i];
        r->head = (uint16_t)((r->head + 1u) % r->cap);
        if (r->count < r->cap) r->count++;
    }
}

size_t ring_copy_latest(const ring_f32_t *r, float *out, size_t n)
{
    if (!r || !r->buf || !out || r->cap == 0) return 0;
    size_t avail = r->count;
    if (n > avail) n = avail;
    size_t start = (size_t)((r->head + r->cap - n) % r->cap);
    for (size_t i = 0; i < n; i++)
        out[i] = r->buf[(start + i) % r->cap];
    return n;
}

/* RBJ biquad, one section. kind: 0 = low-pass, 1 = high-pass. */
static void design_section(biquad_section_t *s, float fs, float fc,
                           float q, int kind)
{
    float w = 2.0f * ALG_PI * fc / fs;
    float cw = cosf(w), sw = sinf(w);
    float alpha = sw / (2.0f * q);
    float a0 = 1.0f + alpha;
    if (kind == 0) {
        s->b0 = (1.0f - cw) * 0.5f / a0;
        s->b1 = (1.0f - cw) / a0;
        s->b2 = s->b0;
    } else {
        s->b0 = (1.0f + cw) * 0.5f / a0;
        s->b1 = -(1.0f + cw) / a0;
        s->b2 = s->b0;
    }
    s->a1 = -2.0f * cw / a0;
    s->a2 = (1.0f - alpha) / a0;
    s->s1 = 0.0f; s->s2 = 0.0f;
}

/* Butterworth section Qs: order 2 -> {0.7071}; order 4 -> {0.5412, 1.3066} */
static int design_cascade(biquad_t *b, float fs, float fc, uint8_t order,
                          int kind)
{
    static const float q2[1] = { 0.70710678f };
    static const float q4[2] = { 0.54119610f, 1.30656297f };
    if (!b || fs <= 0.0f || fc <= 0.0f || fc >= 0.5f * fs) return BAND_EINVAL;
    const float *qs; uint8_t nsec;
    if (order <= 2)      { qs = q2; nsec = 1; }
    else if (order == 4) { qs = q4; nsec = 2; }
    else return BAND_EINVAL;
    for (uint8_t i = 0; i < nsec; i++)
        design_section(&b->sec[b->nsec++], fs, fc, qs[i], kind);
    return BAND_OK;
}

int biquad_design_butter_lp(biquad_t *b, float fs, float fc, uint8_t order)
{
    if (!b) return BAND_EINVAL;
    b->nsec = 0;
    return design_cascade(b, fs, fc, order, 0);
}

int biquad_design_butter_hp(biquad_t *b, float fs, float fc, uint8_t order)
{
    if (!b) return BAND_EINVAL;
    b->nsec = 0;
    return design_cascade(b, fs, fc, order, 1);
}

int biquad_design_butter_bp(biquad_t *b, float fs, float f_lo, float f_hi,
                            uint8_t order)
{
    if (!b || f_lo <= 0.0f || f_hi <= f_lo) return BAND_EINVAL;
    b->nsec = 0;
    int rc = design_cascade(b, fs, f_lo, order, 1);
    if (rc != BAND_OK) return rc;
    if (b->nsec + (order <= 2 ? 1 : 2) > BIQUAD_MAX_SECTIONS)
        return BAND_EINVAL;
    return design_cascade(b, fs, f_hi, order, 0);
}

void biquad_reset(biquad_t *b)
{
    if (!b) return;
    for (uint8_t i = 0; i < b->nsec; i++) b->sec[i].s1 = b->sec[i].s2 = 0.0f;
}

float biquad_step(biquad_t *b, float x)
{
    if (!b) return x;
    for (uint8_t i = 0; i < b->nsec; i++) {
        biquad_section_t *s = &b->sec[i];
        float y = s->b0 * x + s->s1;
        s->s1 = s->b1 * x - s->a1 * y + s->s2;
        s->s2 = s->b2 * x - s->a2 * y;
        x = y;
    }
    return x;
}

void biquad_process(biquad_t *b, const float *in, float *out, size_t n)
{
    if (!b || !in || !out) return;
    for (size_t i = 0; i < n; i++) out[i] = biquad_step(b, in[i]);
}

void resample_linear(const uint64_t *t_in, const float *x_in, size_t n_in,
                     uint64_t t0, float fs_out, float *out, size_t n_out)
{
    if (!t_in || !x_in || !out || n_in == 0 || fs_out <= 0.0f) return;
    size_t j = 0;
    for (size_t k = 0; k < n_out; k++) {
        uint64_t tk = t0 + (uint64_t)((double)k * 1.0e6 / (double)fs_out);
        if (tk <= t_in[0]) { out[k] = x_in[0]; continue; }
        if (tk >= t_in[n_in - 1]) { out[k] = x_in[n_in - 1]; continue; }
        while (j + 1 < n_in - 1 && t_in[j + 1] < tk) j++;
        while (j > 0 && t_in[j] > tk) j--;
        uint64_t dt = t_in[j + 1] - t_in[j];
        float w = dt ? (float)(tk - t_in[j]) / (float)dt : 0.0f;
        out[k] = x_in[j] + w * (x_in[j + 1] - x_in[j]);
    }
}
