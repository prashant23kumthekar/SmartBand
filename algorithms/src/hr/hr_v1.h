/* HR v1 tracker: post-processes v0 spectral estimates.
 *
 * Adds cadence-coincidence confidence reduction, slew-rate limiting
 * and slope extrapolation compensating the 8 s window lag.
 * Candidate-level cadence penalty lives in python/hr_v1.py and
 * moves here when v0 exposes its candidate list.
 * See docs/rnd-analysis-2026-12-20.md.
 */
#ifndef HR_V1_H
#define HR_V1_H

#include <stdbool.h>

typedef struct {
    float track_bpm;
    float slope_bpm_s;
    bool  initialized;
} hr_v1_tracker_t;

typedef struct {
    float hr_bpm;      /* tracked HR, valid if valid==true */
    float confidence;  /* 0..1, reduced on cadence coincidence */
    bool  valid;
} hr_v1_output_t;

void hr_v1_tracker_init(hr_v1_tracker_t *t);

/* Call at 1 Hz with v0 output. cadence_spm <= 0 means unknown. */
hr_v1_output_t hr_v1_tracker_update(hr_v1_tracker_t *t,
                                    float measured_bpm,
                                    float measured_conf,
                                    float cadence_spm);

#endif
