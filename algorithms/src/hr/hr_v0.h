/* SmartBand HR engine v0 - portable C port of ../hr_v0.py
 * Bandpass 0.5-4.0 Hz -> 8 s window spectral peak (40-200 bpm)
 * -> spectral-purity confidence. No tracker/fusion/motion cancel (v1/v2).
 * No heap, no OS calls: suitable for Zephyr firmware and host replay.
 */
#ifndef HR_V0_H
#define HR_V0_H

#include <stdbool.h>
#include <stdint.h>

#define HR_V0_FS        50                 /* Hz */
#define HR_V0_WINDOW    (8 * HR_V0_FS)     /* 400 samples */
#define HR_V0_HR_MIN    40
#define HR_V0_HR_MAX    200
#define HR_V0_CONF_MIN  0.25f              /* below: withhold HR */

typedef struct {
    float t_s;          /* window-end time */
    float hr_bpm;       /* valid only if has_hr */
    float confidence;   /* 0..1 spectral purity */
    bool  has_hr;       /* false = withheld (low confidence) */
} hr_v0_output_t;

typedef struct {
    /* biquad states (2 SOS sections, direct form II transposed) */
    float s[2][2];
    float dc_est;                    /* running DC estimate */
    float buf[HR_V0_WINDOW];         /* filtered ring buffer */
    uint32_t head;                   /* next write index */
    uint32_t count;                  /* total samples pushed */
    uint32_t next_out;               /* sample count of next output */
} hr_v0_t;

void hr_v0_init(hr_v0_t *h);
void hr_v0_push(hr_v0_t *h, float ppg_sample);
/* Returns true once per second (after first 8 s) with a new estimate. */
bool hr_v0_poll(hr_v0_t *h, hr_v0_output_t *out);

#endif /* HR_V0_H */
