/* max86141_profiles.c - profile tables from plan ch.34.
 * LED wiring: LED1 green, LED2 red, LED3 IR. Common values: PD bias
 * 0x15 = 0x11 (0..65 pF), picket-fence on (0x16 = 0x83), LED ranges
 * 0x2A = 0x14 (green 31 mA, red/IR 62 mA), ADC 16 uA both PDs.
 * Green PA 0x63 ~= 12 mA on the 31 mA range (plan example); red/IR
 * starting codes are AGC seeds, trimmed per unit at end-of-line. */
#include "drv_max86141.h"

#define COMMON_FIELDS \
    .adc_range = { 2u, 2u }, .led_range = { 0u, 1u, 1u }, \
    .led_pa = { 0x63u, 0x40u, 0x40u }, .pd_bias = { 1u, 1u }, \
    .dual_pd = true, .lp_mode = true, .picket_fence = true, \
    .timestamp = true /* prox fields zero unless set per-profile */

static const max86_cfg_t profiles[MAX86_PROF_COUNT] = {
    [MAX86_PROF_HR_GREEN_50] = { /* P1: seq 0x01, 0x11=0x29, A_FULL 0x20 */
        .seq = { .slot = { EXP_GREEN }, .led_mask = { 0x01u } },
        .sr_hz = 50u, .smp_ave = 1u, .tint_x10_us = 294u,
        .a_full = 0x20u, COMMON_FIELDS },
    [MAX86_PROF_HR_GREEN_100] = { /* P2 */
        .seq = { .slot = { EXP_GREEN }, .led_mask = { 0x01u } },
        .sr_hz = 100u, .smp_ave = 1u, .tint_x10_us = 294u,
        .a_full = 0x20u, COMMON_FIELDS },
    [MAX86_PROF_HRV_GREEN_200AVG2] = { /* 200 sps avg 2 -> 100 frames/s */
        .seq = { .slot = { EXP_GREEN }, .led_mask = { 0x01u } },
        .sr_hz = 200u, .smp_ave = 2u, .tint_x10_us = 294u,
        .a_full = 0x20u, COMMON_FIELDS },
    [MAX86_PROF_SLEEP_MULTI_50] = { /* seq 0x21/0x03, 0x11=0x2A */
        .seq = { .slot = { EXP_GREEN, EXP_RED, EXP_IR },
                 .led_mask = { 0x01u, 0x02u, 0x04u } },
        .sr_hz = 50u, .smp_ave = 1u, .tint_x10_us = 587u,
        .a_full = 0x30u, COMMON_FIELDS },
    [MAX86_PROF_SPO2_100] = { /* seq 0x32/0x09, 0x11=0x2B, A_FULL 0x40 */
        .seq = { .slot = { EXP_RED, EXP_IR, EXP_AMBIENT },
                 .led_mask = { 0x02u, 0x04u, 0x00u } },
        .sr_hz = 100u, .smp_ave = 1u, .tint_x10_us = 1173u,
        .a_full = 0x40u, COMMON_FIELDS },
    [MAX86_PROF_PROX_WEAR] = { /* P0: pilot 8 sps, thresh 8*2048 counts */
        .seq = { .slot = { EXP_GREEN }, .led_mask = { 0x01u } },
        .sr_hz = 50u, .smp_ave = 1u, .tint_x10_us = 294u,
        .a_full = 0x20u, COMMON_FIELDS,
        .prox_wake = true, .prox_thresh = 8u, .pilot_pa = 0x10u },
};

const max86_cfg_t *max86141_profile(max86_profile_id_t id)
{
    if (id < 0 || id >= MAX86_PROF_COUNT) return NULL;
    return &profiles[id];
}
