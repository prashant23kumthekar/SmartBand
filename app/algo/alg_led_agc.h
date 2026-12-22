/* alg_led_agc: LED drive automatic gain control (plan 24.6, 30.3,
 * Rev B 36.1: 19-bit scale, per-LED 8-bit PA codes). Keeps DC inside
 * [lo_frac, hi_frac] of full scale (524288) by stepping LED current
 * (PA) first and ADC range only at the PA limits. One change per
 * holdoff period; overload (ALC_OVF / near-clip) skips the holdoff.
 * Caller advances time with agc_advance() and applies the command,
 * then tags samples FLAG_AGC_TRANSIENT for 0.5 s. */
#ifndef ALG_LED_AGC_H
#define ALG_LED_AGC_H
#include "alg_common.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float lo_frac, hi_frac; /* DC target window, fraction of full scale
                               (0.40, 0.60) */
    uint8_t pa_min;         /* lowest usable PA code */
    uint8_t pa_step;        /* PA codes per step */
    uint16_t holdoff_ms;    /* min interval between changes */
} agc_cfg_t;

typedef enum { AGC_HOLD, AGC_PA_UP, AGC_PA_DOWN, AGC_RANGE_UP,
               AGC_RANGE_DOWN } agc_action_t;
typedef struct { agc_action_t act; uint8_t pa; uint8_t range; } agc_cmd_t;

typedef struct {
    agc_cfg_t cfg;
    uint32_t now_ms;
    uint32_t last_change_ms;
    bool has_changed;
} agc_t;

int       agc_init(agc_t *a, const agc_cfg_t *c);
void      agc_advance(agc_t *a, uint32_t dt_ms);
/* Decide from measured DC (counts, 19-bit scale). cur_pa/cur_range are
 * the currently applied settings; pa_cap is the profile/thermal cap.
 * Returned pa/range are the new settings to apply (unchanged on HOLD). */
agc_cmd_t agc_update(agc_t *a, float dc_counts, bool alc_ovf,
                     uint8_t cur_pa, uint8_t cur_range, uint8_t pa_cap);

#ifdef __cplusplus
}
#endif
#endif
