/* SmartBand HR engine v0 - portable C port of ../hr_v0.py
 * Differences from Python: Goertzel bank (0.25 bpm steps) instead of
 * 4096-pt FFT - same peak/confidence semantics, MCU-friendly, no FFT lib.
 * Bandpass SOS coefficients identical to scipy butter(2,[0.5,4],fs=50).
 */
#include "hr_v0.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* SOS sections: {b0,b1,b2, a0,a1,a2} */
static const float kSos[2][6] = {
    {0.0365748358f,  0.0731496717f, 0.0365748358f,
     1.0000000000f, -1.4203508209f, 0.5833591230f},
    {1.0000000000f, -2.0000000000f, 1.0000000000f,
     1.0000000000f, -1.9162609215f, 0.9208643588f},
};

void hr_v0_init(hr_v0_t *h)
{
    memset(h, 0, sizeof(*h));
    h->next_out = HR_V0_WINDOW;
}

void hr_v0_push(hr_v0_t *h, float ppg_sample)
{
    /* DC removal: slow tracker (Python subtracts median; causal equiv.) */
    if (h->count == 0) {
        h->dc_est = ppg_sample;
    }
    h->dc_est += 0.001f * (ppg_sample - h->dc_est);
    float x = ppg_sample - h->dc_est;

    for (int i = 0; i < 2; i++) {
        const float *c = kSos[i];
        float y = c[0] * x + h->s[i][0];
        h->s[i][0] = c[1] * x - c[4] * y + h->s[i][1];
        h->s[i][1] = c[2] * x - c[5] * y;
        x = y;
    }

    h->buf[h->head] = x;
    h->head = (h->head + 1) % HR_V0_WINDOW;
    h->count++;
}

/* Goertzel power at one frequency over the Hann-windowed ring buffer. */
static float goertzel_power(const hr_v0_t *h, float freq_hz)
{
    float w = 2.0f * (float)M_PI * freq_hz / HR_V0_FS;
    float coeff = 2.0f * cosf(w);
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;

    for (int n = 0; n < HR_V0_WINDOW; n++) {
        uint32_t idx = (h->head + n) % HR_V0_WINDOW; /* oldest first */
        float hann = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * n /
                                        (HR_V0_WINDOW - 1));
        s0 = h->buf[idx] * hann + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    float power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    return power > 0.0f ? power : 0.0f;
}

bool hr_v0_poll(hr_v0_t *h, hr_v0_output_t *out)
{
    if (h->count < h->next_out) {
        return false;
    }
    h->next_out += HR_V0_FS; /* 1 Hz output */

    /* Spectral scan 40..200 bpm in 0.25 bpm steps */
    enum { STEPS = (HR_V0_HR_MAX - HR_V0_HR_MIN) * 4 + 1 };
    float power[STEPS];
    float total = 0.0f;
    int peak = 0;

    for (int i = 0; i < STEPS; i++) {
        float bpm = HR_V0_HR_MIN + 0.25f * i;
        power[i] = goertzel_power(h, bpm / 60.0f);
        total += power[i];
        if (power[i] > power[peak]) {
            peak = i;
        }
    }

    /* Parabolic interpolation around peak */
    float shift = 0.0f;
    if (peak > 0 && peak < STEPS - 1) {
        float a = power[peak - 1], b = power[peak], c = power[peak + 1];
        float denom = a - 2.0f * b + c;
        if (fabsf(denom) > 1e-12f) {
            shift = 0.5f * (a - c) / denom;
        }
    }
    float hr = HR_V0_HR_MIN + 0.25f * (peak + shift);

    /* Confidence: fraction of in-band power within +-3 bpm of peak */
    float near = 0.0f;
    for (int i = 0; i < STEPS; i++) {
        float bpm = HR_V0_HR_MIN + 0.25f * i;
        if (fabsf(bpm - hr) <= 3.0f) {
            near += power[i];
        }
    }
    float conf = near / (total + 1e-12f);

    out->t_s = (float)h->count / HR_V0_FS;
    out->hr_bpm = hr;
    out->confidence = conf;
    out->has_hr = conf >= HR_V0_CONF_MIN;
    return true;
}
