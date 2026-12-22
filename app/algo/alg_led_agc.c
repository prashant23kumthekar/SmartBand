#include "alg_led_agc.h"

int agc_init(agc_t *a, const agc_cfg_t *c)
{
    if (!a || !c) return BAND_EINVAL;
    a->cfg = *c;
    if (a->cfg.lo_frac <= 0.0f) a->cfg.lo_frac = 0.40f;
    if (a->cfg.hi_frac <= a->cfg.lo_frac) a->cfg.hi_frac = 0.60f;
    if (a->cfg.pa_step == 0) a->cfg.pa_step = 4;
    a->now_ms = 0;
    a->last_change_ms = 0;
    a->has_changed = false;
    return BAND_OK;
}

void agc_advance(agc_t *a, uint32_t dt_ms)
{
    if (a) a->now_ms += dt_ms;
}

static agc_cmd_t make_cmd(agc_t *a, agc_action_t act, uint8_t pa,
                          uint8_t range)
{
    if (act != AGC_HOLD) {
        a->last_change_ms = a->now_ms;
        a->has_changed = true;
    }
    agc_cmd_t cmd;
    cmd.act = act; cmd.pa = pa; cmd.range = range;
    return cmd;
}

agc_cmd_t agc_update(agc_t *a, float dc_counts, bool alc_ovf,
                     uint8_t cur_pa, uint8_t cur_range, uint8_t pa_cap)
{
    const float fs = (float)PPG_FULL_SCALE_19BIT;
    float frac = dc_counts / fs;
    bool urgent = alc_ovf || frac >= 0.98f;
    bool in_holdoff = a->has_changed &&
        (a->now_ms - a->last_change_ms) < a->cfg.holdoff_ms;

    if (urgent || frac > a->cfg.hi_frac) {
        if (!urgent && in_holdoff)
            return make_cmd(a, AGC_HOLD, cur_pa, cur_range);
        /* Bigger step when far above target; urgent always >= 2 steps. */
        int step = a->cfg.pa_step;
        if (urgent || frac > 0.85f) step *= 3;
        else if (frac > 0.72f) step *= 2;
        if (cur_pa > a->cfg.pa_min) {
            int pa = (int)cur_pa - step;
            if (pa < a->cfg.pa_min) pa = a->cfg.pa_min;
            return make_cmd(a, AGC_PA_DOWN, (uint8_t)pa, cur_range);
        }
        if (cur_range > 0)
            return make_cmd(a, AGC_RANGE_DOWN, cur_pa,
                            (uint8_t)(cur_range - 1));
        return make_cmd(a, AGC_HOLD, cur_pa, cur_range);
    }
    if (frac < a->cfg.lo_frac) {
        if (in_holdoff)
            return make_cmd(a, AGC_HOLD, cur_pa, cur_range);
        int step = a->cfg.pa_step;
        if (frac < 0.10f) step *= 3;
        else if (frac < 0.25f) step *= 2;
        if (cur_pa < pa_cap) {
            int pa = (int)cur_pa + step;
            if (pa > pa_cap) pa = pa_cap;
            return make_cmd(a, AGC_PA_UP, (uint8_t)pa, cur_range);
        }
        /* At PA cap: raise ADC range (more sensitive), if available. */
        return make_cmd(a, AGC_RANGE_UP, cur_pa,
                        (uint8_t)(cur_range + 1));
    }
    return make_cmd(a, AGC_HOLD, cur_pa, cur_range);
}
