/* Unit tests for HR v0 API behaviour. Exit 0 = all pass. */
#include "../src/hr/hr_v0.h"

#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int failures = 0;
#define CHECK(cond, name) do { \
    printf("%-46s %s\n", name, (cond) ? "PASS" : "FAIL"); \
    if (!(cond)) failures++; \
} while (0)

int main(void)
{
    hr_v0_t h;
    hr_v0_output_t out;

    /* No output before first 8 s window fills */
    hr_v0_init(&h);
    int early = 0;
    for (int i = 0; i < 7 * HR_V0_FS; i++) {
        hr_v0_push(&h, 1000.0f);
        if (hr_v0_poll(&h, &out)) early++;
    }
    CHECK(early == 0, "no output before 8s window");

    /* Flat signal: withheld or low confidence, never confident HR */
    hr_v0_init(&h);
    int confident_flat = 0, outputs = 0;
    for (int i = 0; i < 30 * HR_V0_FS; i++) {
        hr_v0_push(&h, 1000.0f);
        if (hr_v0_poll(&h, &out)) {
            outputs++;
            if (out.has_hr && out.confidence > 0.5f) confident_flat++;
        }
    }
    CHECK(outputs > 0, "outputs produced at 1Hz after window");
    CHECK(confident_flat == 0, "flat signal never confident HR");

    /* Clean 72 bpm sine: detected within 2 bpm, confident */
    hr_v0_init(&h);
    float last_hr = 0, last_conf = 0;
    int has = 0;
    for (int i = 0; i < 30 * HR_V0_FS; i++) {
        float t = (float)i / HR_V0_FS;
        float ppg = 1000.0f + 10.0f * sinf(2.0f * (float)M_PI * 72.0f / 60.0f * t)
                  + 3.5f * sinf(4.0f * (float)M_PI * 72.0f / 60.0f * t + 0.6f);
        hr_v0_push(&h, ppg);
        if (hr_v0_poll(&h, &out) && out.has_hr) {
            last_hr = out.hr_bpm;
            last_conf = out.confidence;
            has = 1;
        }
    }
    CHECK(has, "clean signal produces HR");
    CHECK(fabsf(last_hr - 72.0f) <= 2.0f, "72 bpm detected within 2 bpm");
    CHECK(last_conf >= HR_V0_CONF_MIN, "confidence above threshold");

    /* Re-init resets state */
    hr_v0_init(&h);
    CHECK(!hr_v0_poll(&h, &out), "re-init resets output");

    printf("\n%s (%d failures)\n", failures ? "FAIL" : "ALL PASS", failures);
    return failures ? 1 : 0;
}
