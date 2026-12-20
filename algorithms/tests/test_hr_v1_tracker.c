/* HR v1 tracker unit tests. Build via make test. */
#include <math.h>
#include <stdio.h>

#include "../src/hr/hr_v1.h"

static int failures = 0;
#define CHECK(name, cond)                                              \
    do {                                                               \
        printf("%s %s\n", (cond) ? "PASS" : "FAIL", name);             \
        if (!(cond)) failures++;                                       \
    } while (0)

int main(void)
{
    hr_v1_tracker_t t;
    hr_v1_output_t o;

    /* Steady HR passes through. */
    hr_v1_tracker_init(&t);
    for (int i = 0; i < 20; i++)
        o = hr_v1_tracker_update(&t, 62.0f, 0.9f, 0.0f);
    CHECK("steady 62 tracked", fabsf(o.hr_bpm - 62.0f) < 1.0f && o.valid);

    /* Ramp: measurement lags truth by 4 s (window centre).
     * Truth rises 70->140 over 60 s; feed lagged measurements and
     * check tracked output is closer to current truth than raw. */
    hr_v1_tracker_init(&t);
    float raw_err = 0, trk_err = 0;
    int n = 0;
    for (int s = 0; s <= 60; s++) {
        float truth = 70.0f + 70.0f * s / 60.0f;
        float lagged = 70.0f + 70.0f * (s > 4 ? s - 4 : 0) / 60.0f;
        o = hr_v1_tracker_update(&t, lagged, 0.9f, 0.0f);
        if (s >= 15) {
            raw_err += fabsf(lagged - truth);
            trk_err += fabsf(o.hr_bpm - truth);
            n++;
        }
    }
    printf("ramp raw MAE %.2f tracked MAE %.2f\n", raw_err / n, trk_err / n);
    CHECK("tracker reduces ramp lag error", trk_err < raw_err * 0.7f);

    /* Cadence coincidence reduces confidence. */
    hr_v1_tracker_init(&t);
    o = hr_v1_tracker_update(&t, 168.0f, 0.9f, 168.0f);
    CHECK("cadence coincidence cuts confidence", o.confidence < 0.6f);

    /* Slew limit: single wild jump is contained. */
    hr_v1_tracker_init(&t);
    for (int i = 0; i < 10; i++)
        o = hr_v1_tracker_update(&t, 70.0f, 0.9f, 0.0f);
    o = hr_v1_tracker_update(&t, 190.0f, 0.9f, 0.0f);
    CHECK("slew limit contains jump", o.hr_bpm < 85.0f);

    printf(failures ? "FAILURES: %d\n" : "ALL PASS\n", failures);
    return failures != 0;
}
