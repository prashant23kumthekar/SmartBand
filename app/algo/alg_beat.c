#include "alg_beat.h"
#include <math.h>
#include <string.h>

int beat_init(beat_det_t *b, float fs)
{
    if (!b || fs < 25.0f) return BAND_EINVAL;
    memset(b, 0, sizeof(*b));
    b->fs = fs;
    return BAND_OK;
}

void beat_reset(beat_det_t *b)
{
    if (b) (void)beat_init(b, b->fs);
}

size_t beat_process(beat_det_t *b, const float *x, size_t n,
                    uint64_t t0_us, beat_t *out, size_t max_out)
{
    if (!b || !x || !out) return 0;
    size_t found = 0;
    const float decay = expf(-1.0f / (1.5f * b->fs)); /* env tau 1.5 s */
    const float refractory = 0.35f * b->fs;            /* samples */
    for (size_t i = 0; i < n; i++) {
        float cur = x[i];
        /* Slope-sum: energy of positive slopes, leaky. */
        float slope = cur - b->x_prev1;
        b->ssf = 0.92f * b->ssf + (slope > 0.0f ? slope : 0.0f);
        if (cur > b->env) b->env = cur;
        else b->env *= decay;
        b->thr = 0.40f * b->env;

        /* Candidate peak at previous sample (needs one lookahead). */
        if (b->sample_idx >= 2 && b->x_prev1 > b->x_prev2 &&
            b->x_prev1 >= cur && b->x_prev1 > b->thr && b->env > 0.0f) {
            float shift = alg_parabolic_shift(b->x_prev2, b->x_prev1, cur);
            float pos = (float)(b->sample_idx - 1) + shift; /* samples */
            float since = b->have_beat
                ? pos - (float)b->last_beat_idx_x100 / 100.0f : 1e9f;
            if (since >= refractory && found < max_out) {
                beat_t *bt = &out[found++];
                /* Peak sits one sample before cur, refined by shift. */
                bt->t_us = t0_us + (uint64_t)(((float)i - 1.0f + shift) *
                                              1.0e6f / b->fs);
                bt->ibi_ms = b->have_beat
                    ? (uint16_t)(since * 1000.0f / b->fs + 0.5f) : 0;
                float conf = alg_clampf(b->x_prev1 / b->env, 0.0f, 1.0f);
                bt->conf = (uint8_t)(100.0f * conf + 0.5f);
                if (bt->ibi_ms > 0) {
                    if (b->ibi_n < 5) b->ibi_hist[b->ibi_n++] = bt->ibi_ms;
                    else {
                        memmove(&b->ibi_hist[0], &b->ibi_hist[1],
                                4 * sizeof(uint16_t));
                        b->ibi_hist[4] = bt->ibi_ms;
                    }
                }
                b->last_beat_idx_x100 = (uint64_t)(pos * 100.0f + 0.5f);
                b->have_beat = true;
            }
        }
        b->x_prev2 = b->x_prev1;
        b->x_prev1 = cur;
        b->sample_idx++;
    }
    return found;
}
