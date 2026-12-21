#include "hr_v1.h"

#include <math.h>

#define SLEW_BPM_S   3.0f /* Rev B v0.6 §5.4: sustained physiological slew clamp ~3 bpm/s */
#define WINDOW_LAG_S 4.0f /* 8 s window centre is 4 s behind its end */
#define CONF_MIN     0.15f

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

void hr_v1_tracker_init(hr_v1_tracker_t *t)
{
    t->track_bpm = 0.0f;
    t->slope_bpm_s = 0.0f;
    t->initialized = false;
}

hr_v1_output_t hr_v1_tracker_update(hr_v1_tracker_t *t,
                                    float measured_bpm,
                                    float measured_conf,
                                    float cadence_spm)
{
    hr_v1_output_t out;
    out.confidence = measured_conf;
    if (cadence_spm > 0.0f &&
        fabsf(measured_bpm - cadence_spm) < 6.0f /* §5.3 cadence-proximity band */) {
        out.confidence *= 0.6f; /* may be cadence, not pulse */
    }

    if (!t->initialized) {
        t->track_bpm = measured_bpm;
        t->slope_bpm_s = 0.0f;
        t->initialized = true;
    } else {
        /* Alpha-beta tracker. Measurement estimates HR at t-4s
         * (window centre); residual is against predicted past. */
        float prev = t->track_bpm;
        t->track_bpm += t->slope_bpm_s; /* predict 1 s */
        float residual = clampf(measured_bpm -
            (t->track_bpm - WINDOW_LAG_S * t->slope_bpm_s), -32.0f, 32.0f);
        t->track_bpm += 0.5f * residual;
        t->slope_bpm_s = clampf(t->slope_bpm_s +
            0.2f * residual / WINDOW_LAG_S, -SLEW_BPM_S, SLEW_BPM_S);
        t->track_bpm = prev + clampf(t->track_bpm - prev,
                                     -SLEW_BPM_S, SLEW_BPM_S);
    }

    out.hr_bpm = t->track_bpm;
    out.valid = out.confidence >= CONF_MIN;
    return out;
}
