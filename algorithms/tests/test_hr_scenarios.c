/* Synthetic scenario harness - mirrors ../hr_v0.py main().
 * Build: gcc -O2 -Wall -o hr_v0_test hr_v0.c test_main.c -lm
 */
#include "../src/hr/hr_v0.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static uint32_t rng_state = 1;
static float randn(void) /* Box-Muller on LCG */
{
    rng_state = rng_state * 1664525u + 1013904223u;
    float u1 = (rng_state >> 8) / 16777216.0f + 1e-9f;
    rng_state = rng_state * 1664525u + 1013904223u;
    float u2 = (rng_state >> 8) / 16777216.0f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
}

typedef struct {
    const char *name;
    float hr, hr_end, cadence, artifact, ac, noise, gate;
} scenario_t;

static void run(const scenario_t *sc)
{
    const int dur_s = 60;
    hr_v0_t h;
    hr_v0_init(&h);
    rng_state = 1;

    double phase = 0.0, err_sum = 0.0, abs_sum = 0.0;
    int n = 0, missing = 0, total_out = 0;

    for (int i = 0; i < dur_s * HR_V0_FS; i++) {
        float t = (float)i / HR_V0_FS;
        float hr_t = sc->hr + (sc->hr_end - sc->hr) * t / dur_s;
        phase += 2.0 * M_PI * (hr_t / 60.0) / HR_V0_FS;
        float ppg = 1000.0f + sc->ac * (sinf((float)phase) +
                    0.35f * sinf(2.0f * (float)phase + 0.6f));
        if (sc->cadence > 0 && sc->artifact > 0) {
            ppg += sc->artifact * sc->ac *
                   sinf(2.0f * (float)M_PI * sc->cadence / 60.0f * t);
        }
        ppg += randn() * sc->noise * sc->ac;

        hr_v0_push(&h, ppg);
        hr_v0_output_t out;
        if (hr_v0_poll(&h, &out)) {
            total_out++;
            float truth = sc->hr + (sc->hr_end - sc->hr) *
                          out.t_s / dur_s;
            if (!out.has_hr) {
                missing++;
            } else {
                double e = out.hr_bpm - truth;
                err_sum += e;
                abs_sum += fabs(e);
                n++;
            }
        }
    }
    double mae = n ? abs_sum / n : NAN;
    double bias = n ? err_sum / n : NAN;
    double miss = total_out ? 100.0 * missing / total_out : 0.0;
    int ok = mae <= sc->gate && fabs(bias) <= 2.0 && miss <= 5.0;
    printf("%-28s MAE %5.2f bpm  bias %+5.2f  missing %4.1f%%  "
           "gate <=%.0f  %s\n",
           sc->name, mae, bias, miss, sc->gate, ok ? "PASS" : "FAIL");
}

int main(void)
{
    printf("HR v0 C port on synthetic PPG (baseline only -- "
           "not validation)\n\n");
    const scenario_t scenarios[] = {
        {"Rest 62 bpm",              62,  62,   0, 0.0f, 10, 0.05f, 2},
        {"Sleep 54 bpm, low perf",   54,  54,   0, 0.0f,  4, 0.08f, 2},
        {"Walk 98, cadence 110",     98,  98, 110, 0.4f, 10, 0.05f, 3},
        {"Run 152, cadence 170",    152, 152, 170, 0.8f, 10, 0.05f, 3},
        {"Run cadence-lock 165/168",165, 165, 168, 1.2f, 10, 0.05f, 3},
        {"HR ramp 70->140",          70, 140,   0, 0.0f, 10, 0.05f, 3},
    };
    for (size_t i = 0; i < sizeof(scenarios) / sizeof(scenarios[0]); i++) {
        run(&scenarios[i]);
    }
    printf("\nExpected: rest/sleep/walk pass; cadence-lock and ramp "
           "fail --\nsame as Python v0. That failure is the v1/v2 "
           "requirement.\n");
    return 0;
}
