#include "../src/ppg/dsp_ppg.h"
#include "../src/ppg/alg_sqi.h"
#include "../src/common/band_types.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    dsp_ppg_t d; dsp_ppg_cfg_t cfg = {100.0f, 0.3f, 0.5f, 5.0f};
    assert(dsp_ppg_init(&d, &cfg) == 0);
    assert(dsp_ppg_init(&d, NULL) != 0);
    enum { N = 500 };
    uint32_t raw[N]; uint8_t flags[N]; float filt[N], dc[N], pi[N];
    for (int i = 0; i < N; i++) {
        raw[i] = 200000 + (uint32_t)(4000 * sin(2 * 3.14159265 * 1.2 * i / 100.0));
        flags[i] = 0;
    }
    dsp_ppg_push(&d, raw, flags, N, filt, dc, pi);
    assert(dc[N-1] > 150000 && dc[N-1] < 250000);
    assert(pi[N-1] > 0.1f);
    /* long gap resets and reports pi=0 */
    memset(flags, FLAG_GAP, sizeof(flags));
    dsp_ppg_push(&d, raw, flags, N, filt, dc, pi);
    assert(pi[N-1] == 0.0f);
    /* SQI: good signal publishes, gap does not */
    sqi_in_t good = {2.0f, 0.9f, 72, 71, 0.01f, 1.0f, 0};
    assert(sqi_compute(&good) >= SQI_PUBLISH_MIN);
    good.flags = FLAG_GAP;
    assert(sqi_compute(&good) == 0);
    /* batch sizing / widths (compile-time) */
    _Static_assert(PPG_BATCH_FRAMES == 72, "f[72]");
    _Static_assert(sizeof(((minute_stats_t*)0)->rmssd_ms) == 2, "uint16");
    printf("test_dsp_ppg_sqi PASS\n");
    return 0;
}
