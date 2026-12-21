/* Profile tables, Rev B v0.6 §4.1. Register values are in the plan
 * table; this file carries the logical configuration sensor_hub maps
 * to registers. TIME_STAMP_EN is mandatory in every profile.
 * P1/P3 are CONTINUOUS (no windowed/spot duty cycling). */
#include "max86141.h"

static const max86_cfg_t profiles[MAX86_PROF_COUNT] = {
    [MAX86_PROF_HR_GREEN_50] = { /* P1: reg 0x11=0x29 0x12=0x08 A_FULL=0x20 */
        .seq = {{EXP_GREEN}, {0x01}}, .sr_hz = 50, .smp_ave = 1,
        .tint_x10_us = 294, .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0x63, 0, 0}, .pd_bias = {0x1, 0x1}, .a_full = 0x20,
        .dual_pd = true, .lp_mode = true, .picket_fence = true,
        .timestamp = true },
    [MAX86_PROF_HR_GREEN_100] = { /* P2: 0x11=0x29 0x12=0x18 A_FULL=0x20 */
        .seq = {{EXP_GREEN}, {0x01}}, .sr_hz = 100, .smp_ave = 1,
        .tint_x10_us = 294, .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0x63, 0, 0}, .pd_bias = {0x1, 0x1}, .a_full = 0x20,
        .dual_pd = true, .lp_mode = true, .picket_fence = true,
        .timestamp = true },
    [MAX86_PROF_HRV_GREEN_200AVG2] = { /* 0x12=0x21, 100 frames/s */
        .seq = {{EXP_GREEN}, {0x01}}, .sr_hz = 200, .smp_ave = 2,
        .tint_x10_us = 294, .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0x63, 0, 0}, .pd_bias = {0x1, 0x1}, .a_full = 0x20,
        .dual_pd = true, .lp_mode = true, .picket_fence = true,
        .timestamp = true },
    [MAX86_PROF_SLEEP_MULTI_50] = { /* P3: seq G/R/IR 0x11=0x2A A_FULL=0x30 */
        .seq = {{EXP_GREEN, EXP_RED, EXP_IR}, {0x01, 0x02, 0x04}},
        .sr_hz = 50, .smp_ave = 1, .tint_x10_us = 587,
        .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0x63, 0x52, 0x52}, .pd_bias = {0x1, 0x1}, .a_full = 0x30,
        .dual_pd = true, .lp_mode = true, .picket_fence = true,
        .timestamp = true },
    [MAX86_PROF_SPO2_100] = { /* P4: red/IR/ambient 0x11=0x2B A_FULL=0x40 */
        .seq = {{EXP_RED, EXP_IR, EXP_AMBIENT}, {0x02, 0x04, 0x00}},
        .sr_hz = 100, .smp_ave = 1, .tint_x10_us = 1173,
        .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0, 0x52, 0x52}, .pd_bias = {0x1, 0x1}, .a_full = 0x40,
        .dual_pd = true, .lp_mode = true, .picket_fence = true,
        .timestamp = true },
    [MAX86_PROF_PROX_WEAR] = { /* P0: pilot 8 sps, PROX_INT only */
        .seq = {{EXP_PILOT}, {0x01}}, .sr_hz = 8, .smp_ave = 1,
        .tint_x10_us = 294, .adc_range = {2, 2}, .led_range = {0, 0, 0},
        .led_pa = {0x10, 0, 0}, .pd_bias = {0x1, 0x1}, .a_full = 0x20,
        .dual_pd = false, .lp_mode = true, .picket_fence = true,
        .timestamp = true, .prox_wake = true,
        .prox_thresh = 0x08, .pilot_pa = 0x10 },
};

const max86_cfg_t *max86141_profile(max86_profile_id_t id)
{
    return id < MAX86_PROF_COUNT ? &profiles[id] : (const max86_cfg_t *)0;
}
