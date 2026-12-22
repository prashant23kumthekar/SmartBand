/* alg_hrv: HRV window metrics from beat IBIs (plan 5.4, 24.7, 30.10).
 * RMSSD / SDNN / pNN50 / mean HR over a window (300 s nominal), with
 * artefact correction (IBI deviating >20% from the local 5-beat median
 * is replaced by that median, cf. algorithms/python/mobile_algos.py)
 * and the v0.6 validity gate: at least 90% of beats valid
 * (BAND_HRV_MIN_VALID_PCT) or no metric is reported. */
#ifndef ALG_HRV_H
#define ALG_HRV_H
#include "alg_common.h"
#include "band_config.h"
#ifdef __cplusplus
extern "C" {
#endif

#define HRV_MAX_BEATS 640 /* 300 s at up to ~128 bpm, plus margin */

typedef struct {
    uint16_t window_s;
    float ibi[HRV_MAX_BEATS]; /* corrected IBIs, ms */
    uint16_t n;               /* stored (valid) IBIs */
    uint16_t good, bad;       /* validity accounting */
    uint16_t corrected;       /* artefacts replaced by local median */
    uint64_t window_start_us;
    uint64_t last_beat_us;
    float recent[5];          /* last good IBIs for local median */
    uint8_t recent_n;
} hrv_t;

int  hrv_init(hrv_t *h, uint16_t window_s); /* 300 s nominal */
void hrv_reset(hrv_t *h);
/* motion_ok=false (or conf < 50) marks the beat invalid: counted
 * against the gate, not stored. */
void hrv_add_beat(hrv_t *h, const beat_t *b, bool motion_ok);
bool hrv_ready(const hrv_t *h); /* window span covered, enough beats */
/* Fill out (valid_pct always set). Returns BAND_OK, or BAND_EAGAIN if
 * below the 90% valid gate / too few beats: no guessed numbers. */
int  hrv_compute(hrv_t *h, hrv_window_t *out);

#ifdef __cplusplus
}
#endif
#endif
