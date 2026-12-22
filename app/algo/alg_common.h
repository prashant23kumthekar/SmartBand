/* alg_common: shared DSP primitives for the pure-C algorithm library.
 * Plan ch.24.1. No RTOS calls; host-testable. All state lives in the
 * caller-owned context structs, sized at compile time. */
#ifndef ALG_COMMON_H
#define ALG_COMMON_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

#ifndef ALG_PI
#define ALG_PI 3.14159265358979323846f
#endif

/* User / device configuration consumed by alg_kcal, alg_vo2 and
 * alg_sleep_epoch (plan 24.9 names these types without defining them;
 * alg_common is their home). */
typedef struct {
    uint8_t age_years;
    uint8_t sex;          /* 0 = female, 1 = male */
    uint8_t height_cm;
    float   weight_kg;
    uint8_t hr_rest_bpm;  /* 0 = unknown */
    uint8_t hr_max_bpm;   /* 0 = estimate as 220 - age */
} user_profile_t;

typedef struct {
    float   sleep_act_scale; /* act_count / scale = Cole-Kripke counts */
    uint8_t hr_rest_bpm;     /* sleep HR prior reference, 0 = disabled */
    uint8_t flip_epochs;     /* hysteresis: epochs to flip sleep state */
} band_cfg_t;

/* ---- small helpers ---- */
static inline float alg_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}
float alg_mean(const float *x, size_t n);
float alg_median(float *scratch, const float *x, size_t n); /* scratch >= n */
float alg_rms(const float *x, size_t n);
/* Parabolic peak shift in bins from three samples a,b,c (b = peak). */
float alg_parabolic_shift(float a, float b, float c);
/* Hann-windowed Goertzel power of x[0..n) at freq_hz. */
float alg_goertzel_power(const float *x, size_t n, float fs, float freq_hz);

/* ---- ring buffer (storage owned by caller) ---- */
typedef struct { float *buf; uint16_t cap, head, count; } ring_f32_t;
void   ring_init(ring_f32_t *r, float *storage, uint16_t cap);
void   ring_push(ring_f32_t *r, const float *x, size_t n);
/* Copy newest n samples, oldest first. Returns samples copied. */
size_t ring_copy_latest(const ring_f32_t *r, float *out, size_t n);

/* ---- biquad cascade (portable-C DF2T, CMSIS-compatible semantics) ---- */
#define BIQUAD_MAX_SECTIONS 4
typedef struct {
    float b0, b1, b2, a1, a2; /* a0 normalised to 1 */
    float s1, s2;             /* DF2T state */
} biquad_section_t;
typedef struct {
    biquad_section_t sec[BIQUAD_MAX_SECTIONS];
    uint8_t nsec;
} biquad_t;
/* Butterworth band-pass: order 2 = 1 HP + 1 LP section, order 4 = 2 + 2
 * (plan 5.3: 0.5-5 Hz, 4th order). RBJ design, Q from Butterworth poles. */
int   biquad_design_butter_bp(biquad_t *b, float fs, float f_lo, float f_hi,
                              uint8_t order);
int   biquad_design_butter_lp(biquad_t *b, float fs, float fc, uint8_t order);
int   biquad_design_butter_hp(biquad_t *b, float fs, float fc, uint8_t order);
void  biquad_reset(biquad_t *b);
float biquad_step(biquad_t *b, float x);
void  biquad_process(biquad_t *b, const float *in, float *out, size_t n);

/* Linear-interpolation resample of timestamped samples onto a uniform
 * grid: out[k] at t0 + k/fs_out (plan 30.4). Holds end values outside
 * the input range; never reads beyond n_in - 1. */
void resample_linear(const uint64_t *t_in, const float *x_in, size_t n_in,
                     uint64_t t0, float fs_out, float *out, size_t n_out);

#ifdef __cplusplus
}
#endif
#endif
