/* alg_beat: beat detection on the motion-cancelled PPG (plan 5.4,
 * 24.7, 30.9). Adaptive-threshold peak detection with slope-sum
 * confirmation, 300 ms refractory, parabolic sub-sample peak timing
 * (better than 10 ms at 100 Hz). Runs on the fused signal at 100 Hz
 * (200 Hz option in sleep). */
#ifndef ALG_BEAT_H
#define ALG_BEAT_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float fs;
    float env;          /* decaying peak envelope */
    float thr;          /* adaptive threshold = 0.4 * env */
    float x_prev2, x_prev1;
    float ssf;          /* slope-sum function accumulator */
    uint64_t sample_idx;   /* index of next sample */
    uint64_t last_beat_idx_x100; /* refined beat position, samples x100 */
    bool have_beat;
    uint16_t ibi_hist[5];
    uint8_t ibi_n;
} beat_det_t;

int    beat_init(beat_det_t *b, float fs);
void   beat_reset(beat_det_t *b);
/* Feed n filtered samples starting at t0_us. Writes up to max_out beats
 * (t_us refined, ibi_ms since previous beat, conf 0..100) and returns
 * the beat count. Streaming: safe across arbitrary chunk boundaries. */
size_t beat_process(beat_det_t *b, const float *x, size_t n,
                    uint64_t t0_us, beat_t *out, size_t max_out);

#ifdef __cplusplus
}
#endif
#endif
