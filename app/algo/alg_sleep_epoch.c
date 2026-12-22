#include "alg_sleep_epoch.h"
#include <string.h>

/* Cole-Kripke (1992) kernel, offsets -4..+2; D < 1 => sleep. */
static const float kCk[7] = { 106.0f, 54.0f, 58.0f, 76.0f,
                              230.0f, 74.0f, 67.0f };

int sleep_epoch_init(sleep_epoch_t *s, const band_cfg_t *c)
{
    if (!s) return BAND_EINVAL;
    memset(s, 0, sizeof(*s));
    if (c) s->cfg = *c;
    if (s->cfg.sleep_act_scale <= 0.0f) s->cfg.sleep_act_scale = 16.0f;
    if (s->cfg.flip_epochs == 0) s->cfg.flip_epochs = 10;
    return BAND_OK;
}

void sleep_epoch_reset(sleep_epoch_t *s)
{
    if (!s) return;
    band_cfg_t cfg = s->cfg;
    (void)sleep_epoch_init(s, &cfg);
}

sleep_decision_t sleep_epoch_push(sleep_epoch_t *s, const epoch_feat_t *f)
{
    if (!s || !f) return SL_AWAKE;
    float act = (float)f->act_count / s->cfg.sleep_act_scale;
    if (!f->wear) act = 0.0f; /* off-wrist: no evidence either way */
    if (s->hist_n < 7) {
        /* Pad the past with the first epoch's activity. */
        if (s->hist_n == 0)
            for (int i = 0; i < 7; i++) s->act_hist[i] = act;
        s->hist_n++;
    }
    memmove(&s->act_hist[0], &s->act_hist[1], 6 * sizeof(float));
    s->act_hist[6] = act;
    if (s->hist_n < 3) return s->asleep ? SL_ASLEEP : SL_AWAKE;

    /* Score the epoch 2 back (kernel centre), D in CK units. Activity
     * is capped per epoch as in the original actigraphy scaling. */
    float d = 0.0f;
    for (int i = 0; i < 7; i++)
        d += kCk[i] * alg_clampf(s->act_hist[i], 0.0f, 300.0f);
    d *= 0.001f;
    /* HR prior: HR well above resting argues wake; near/below resting
     * argues sleep. RMSSD high (deep-sleep-like) nudges sleep. */
    if (s->cfg.hr_rest_bpm > 0 && f->hr_mean > 0) {
        float over = (float)f->hr_mean - (float)s->cfg.hr_rest_bpm;
        if (over > 12.0f) d += 0.08f * (over - 12.0f);
        else if (over < 2.0f) d *= 0.8f;
    }
    if (f->rmssd >= 50) d *= 0.9f;
    if (f->still_pct >= 95 && f->wear) d *= 0.85f;
    s->last_score = d;
    bool epoch_asleep = d < 1.0f && f->wear;

    if (epoch_asleep == s->asleep) {
        s->disagree_run = 0;
        return s->asleep ? SL_ASLEEP : SL_AWAKE;
    }
    if (++s->disagree_run >= s->cfg.flip_epochs) {
        s->asleep = epoch_asleep;
        s->disagree_run = 0;
        return s->asleep ? SL_ONSET : SL_OFFSET;
    }
    return s->asleep ? SL_ASLEEP : SL_AWAKE;
}
